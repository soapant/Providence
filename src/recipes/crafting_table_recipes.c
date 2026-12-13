#include "recipes.h"
#include "module_init.h"

RECIPES("crafting_table",
    R(IN(RI("Oak Log", 1)), OUT(RI("Oak Planks", 4))),
    R(IN(RI("Grass", 1)), OUT(RI("Dirt", 4))),
    R(SHAPED(RI("Stick", 4), "A..", "A..", "...", SKEY('A', "Oak Planks"))),
    R(SHAPED(RI("Stick", 4), ".A.", ".A.", "...", SKEY('A', "Oak Planks"))),
    R(SHAPED(RI("Furnace", 1), "AAA", "A.A", "AAA", SKEY('A', "Cobblestone"))),
    R(SHAPED(RI("Wooden Pickaxe", 1), "AAA", ".B.", ".B.", SKEY('A', "Oak Planks"), SKEY('B', "Stick"))),
    R(SHAPED(RI("Wooden Axe", 1), "AA.", "AB.", ".B.", SKEY('A', "Oak Planks"), SKEY('B', "Stick"))),
    R(SHAPED(RI("Wooden Shovel", 1), "A..", "B..", "B..", SKEY('A', "Oak Planks"), SKEY('B', "Stick"))),
    R(SHAPED(RI("Wooden Sword", 1), "A..", "A..", "B..", SKEY('A', "Oak Planks"), SKEY('B', "Stick"))),
    R(SHAPED(RI("Wooden Hoe", 1), "AA.", ".B.", ".B.", SKEY('A', "Oak Planks"), SKEY('B', "Stick"))),
    R(SHAPED(RI("Stone Pickaxe", 1), "AAA", ".B.", ".B.", SKEY('A', "Cobblestone"), SKEY('B', "Stick"))),
    R(SHAPED(RI("Stone Axe", 1), "AA.", "AB.", ".B.", SKEY('A', "Cobblestone"), SKEY('B', "Stick"))),
    R(SHAPED(RI("Stone Shovel", 1), "A..", "B..", "B..", SKEY('A', "Cobblestone"), SKEY('B', "Stick"))),
    R(SHAPED(RI("Stone Sword", 1), "A..", "A..", "B..", SKEY('A', "Cobblestone"), SKEY('B', "Stick"))),
    R(SHAPED(RI("Stone Hoe", 1), "AA.", ".B.", ".B.", SKEY('A', "Cobblestone"), SKEY('B', "Stick"))),
);
