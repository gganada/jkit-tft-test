/*
 * eval_firmware.c - runs the firmware's own int8 kernel (core/mlp.c) over a whole
 * evaluation set and compares every logit with the TFLite reference.
 *
 * input file (written by tools/model/eval_firmware.py):
 *   "EVAL" u32 count, then per image: label u8, 784 pixels, 15 reference logits (int8)
 * output: one line per test set name given by the label range, plus totals
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mlp.h"
#include "recog.h"

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: eval_firmware SET.bin\n");
        return 2;
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    char magic[4];
    uint32_t n;
    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, "EVAL", 4) || fread(&n, 4, 1, f) != 1) {
        fprintf(stderr, "bad file\n");
        return 2;
    }
    uint32_t mismatched = 0;
    uint32_t total[MODEL_CLASSES] = { 0 }, correct[MODEL_CLASSES] = { 0 }, correct_masked[MODEL_CLASSES] = { 0 };
    uint32_t unsure = 0, unsure_wrong_avoided = 0, accepted_wrong = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint8_t label, px[MODEL_INPUTS];
        int8_t ref[MODEL_CLASSES], got[MODEL_CLASSES];
        if (fread(&label, 1, 1, f) != 1 || fread(px, 1, sizeof(px), f) != sizeof(px) ||
            fread(ref, 1, sizeof(ref), f) != sizeof(ref) || label >= MODEL_CLASSES) {
            fprintf(stderr, "truncated at %u\n", (unsigned)i);
            return 2;
        }
        mlp_run(px, got, 0);
        if (memcmp(got, ref, sizeof(got))) mismatched++;
        recog_result_t r;
        recog_decide(got, MASK_ALL, &r);
        total[label]++;
        correct[label] += r.cls == label;
        /* context the kit applies: problem answers are digits only */
        uint16_t mask = label < 10 ? MASK_DIGITS : MASK_ALL;
        recog_decide(got, mask, &r);
        correct_masked[label] += r.cls == label;
        if (r.status == RECOG_UNSURE) {
            unsure++;
            unsure_wrong_avoided += r.cls != label;
        } else if (r.cls != label) {
            accepted_wrong++;
        }
    }
    fclose(f);
    printf("images %u\nbit_exact %u\n", (unsigned)n, (unsigned)(n - mismatched));
    for (int c = 0; c < MODEL_CLASSES; c++)
        printf("class %d %u %u %u\n", c, (unsigned)total[c], (unsigned)correct[c], (unsigned)correct_masked[c]);
    printf("unsure %u %u\naccepted_wrong %u\n", (unsigned)unsure, (unsigned)unsure_wrong_avoided, (unsigned)accepted_wrong);
    return mismatched ? 1 : 0;
}
