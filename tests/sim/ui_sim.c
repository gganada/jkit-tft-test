/*
 * ui_sim.c - renders the app's screens on the PC: build/sim/<scene>.ppm (+ .png via make sim)
 * Exit status is non-zero if any drawing call misused the LCD window protocol.
 */
#include <stdio.h>
#include <string.h>
#include "sim.h"
#include "theme.h"
#include "calib.h"
#include "ui.h"
#include "sim_scenes.h"

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    int bad = 0;
    for (size_t i = 0; i < sim_scene_count; i++) {
        char path[512];
        sim_reset(0);
        sim_scenes[i].draw();
        snprintf(path, sizeof(path), "%s/%s.ppm", dir, sim_scenes[i].name);
        sim_write_ppm(path);
        printf("%-20s %s%s\n", sim_scenes[i].name, path, sim_errors ? "  (LCD protocol errors!)" : "");
        if (sim_errors) bad = 1;
    }
    return bad;
}
