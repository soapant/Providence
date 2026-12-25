#include "quests.h"
#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include "energy_tier.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define RING_CELL_ASPECT 1.0
#define RING_MIN_RADIUS  1.0   
#define RING_SPACING     3.0   

typedef struct {
    int count;       
    double rx, ry;   
    double cx, cy;   
} OreRing;

static void titleCase(const char *src, char *dst, size_t cap) {
    size_t j = 0;
    int newWord = 1;
    for (size_t i = 0; src[i] && j + 1 < cap; i++) {
        char c = src[i];
        if (c == '_') {
            dst[j++] = ' ';
            newWord = 1;
        } else {
            dst[j++] = newWord ? (char)toupper((unsigned char)c) : c;
            newWord = 0;
        }
    }
    dst[j] = '\0';
}

static OreRing oreRingLayout(void) {
    OreRing r = {0};
    for (int i = 0; i < MaterialData_Count(); i++)
        if (MaterialData_Get(i)->hasOre) r.count++;

    r.ry = fmax(RING_MIN_RADIUS, r.count * RING_SPACING / (4.0 * M_PI));
    r.rx = r.ry / RING_CELL_ASPECT;

    r.cx = r.rx + 1.0;
    r.cy = r.ry + 1.0;
    return r;
}

void QuestRegOres(void) {
    OreRing ring = oreRingLayout();
    char buf[512];

    snprintf(buf, sizeof buf,
             "opt_main | Optional | icon:Iron Ore | pos:%.3f,%.3f | scale:6"
             " tasks: check | rewards: 1 ULV Mystery Box |"
             " desc: Optional quests for skipping the tedious parts of the game,"
             " like exploring for ores. Check them off to get starter ores and"
             " other useful supplies so you can focus on building and automating."
             " None of these are required.",
             ring.cx, ring.cy);
    quest(buf);

    if (ring.count == 0) return;

    int k = 0;
    for (int i = 0; i < MaterialData_Count(); i++) {
        const MaterialData *m = MaterialData_Get(i);
        if (!m->hasOre) continue;

        double angle = -M_PI / 2.0 + 2.0 * M_PI * k / ring.count;  
        double x = ring.cx + ring.rx * cos(angle);
        double y = ring.cy + ring.ry * sin(angle);
        k++;

        char display[64];
        titleCase(m->name, display, sizeof display);

        snprintf(buf, sizeof buf,
                 "opt_ore_%s | %s Ore | icon:%s Ore | pos:%.3f,%.3f | scale:1.5 | repeatable:600s|"
                 " dep:opt_main | tasks: check | rewards: 64 %s Ore",
                 m->name, display, display, x, y, display);
        quest(buf);
    }
}

QUEST_CHAPTER(OptionalQuests, "optional", "Optional QOL", "Iron Ore", VOLT_ULV) {
    QuestRegOres();
}
