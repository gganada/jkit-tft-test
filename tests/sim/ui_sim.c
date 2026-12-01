/*
 * ui_sim.c - renders app screens on the PC: build/sim/<scene>.ppm (+ .png via make sim)
 * Exit status is non-zero if any drawing call misused the LCD window protocol.
 */
#include <stdio.h>
#include <string.h>
#include "sim.h"
#include "theme.h"
#include "ui_preview.h"

typedef struct { const char *name; void (*draw)(void); } scene_t;

static const scene_t scenes[] = {
    { "layout_preview", ui_layout_preview },
};

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    int bad = 0;
    for (size_t i = 0; i < sizeof(scenes) / sizeof(scenes[0]); i++) {
        char path[512];
        sim_reset(0);
        scenes[i].draw();
        snprintf(path, sizeof(path), "%s/%s.ppm", dir, scenes[i].name);
        sim_write_ppm(path);
        printf("%-20s %s%s\n", scenes[i].name, path, sim_errors ? "  (LCD protocol errors!)" : "");
        if (sim_errors) bad = 1;
    }
    return bad;
}
