#include "quests.h"

QUEST_CHAPTER(ULVQuests, "ulv", "ULV: The Beginning", "ULV Circuit", VOLT_ULV) {
  quest("oak_log | Log | icon:Oak Log | pos:0,2 | tasks: have 2 Oak Log |"
        " rewards: 16 Oak Log |"
        " desc: Punch a tree and grab some logs. You'll need wood for tools "
        "and the first few crafts.");

  quest("planks | Planks and Sticks | icon:Oak Planks | pos:1,2 |"
        " dep:oak_log | tasks: have 8 Oak Planks; have 4 Stick |"
        " rewards: 16 Oak Planks |"
        " desc: Turn logs into planks, then sticks. The 3x3 crafting grid is "
        "right in your inventory (E), no crafting table block needed.");

  quest("stone_age | Stone and Fire | icon:Furnace | pos:2,2 | scale:1.2 |"
        " dep:planks | tasks: have 1 Stone Pickaxe; have 1 Furnace |"
        " rewards: 16 Cobblestone |"
        " desc: Mine some cobblestone, make a stone pickaxe, then a furnace. "
        "The furnace smelts 3 raw ore into 1 ingot.");

  quest("ore_veins | Ore Veins | icon:Copper Ingot | pos:3,2 |"
        " dep:stone_age | tasks: have 1 Copper Ingot; have 1 Tin Ingot;"
        " have 1 Lead Ingot | rewards: 8 Copper Ingot; 4 Tin Ingot; 4 Lead Ingot |"
        " desc: Ores spawn as surface veins. Break a vein block to get ore, "
        "and the vein doesn't run out. Smelt up some copper, tin, and lead."
        "If you dont want to explore in the Optional Chapter there are repeatable quests to get infinite ore block for any ore");

  quest("hand_tools | Hand Tools | icon:Copper Hammer | pos:4,2 |"
        " dep:ore_veins | tasks: have 1 Copper Hammer; have 1 Copper Wire Cutter;"
        " have 1 Copper Mortar | rewards: 4 Copper Plate |"
        " desc: Make a hammer, wire cutter, and mortar. Hammer makes plates "
        "and foil, wire cutters make wire, and the mortar grinds soft stuff "
        "into dust.");

  quest("circuit_board | Circuit Board | icon:Circuit Board | pos:5,2 |"
        " dep:hand_tools | tasks: have 1 Circuit Board |"
        " rewards: 4 Copper 2x Wire |"
        " desc: Cut copper into 2x wire and combine it with resin for a board. "
        "For resin, mortar a log into wood dust, then mortar the dust.");

  quest("resistors | Resistors | icon:Resistor | pos:6,2 |"
        " dep:circuit_board | tasks: have 2 Resistor |"
        " rewards: 2 Resistor |"
        " desc: Resistors are carbon dust plus copper 1x wire. You can get "
        "carbon dust by hammering raw carbon ore.");

  quest("capacitors | Capacitors | icon:Capacitor | pos:7,2 |"
        " dep:resistors | tasks: have 2 Capacitor |"
        " rewards: 2 Capacitor |"
        " desc: Capacitors need tin foil and a bit of resin. Hammer a tin "
        "ingot into a plate, then hammer the plate into foil.");

  quest("solder_wire | Solder Wire | icon:Solder 1x Wire | pos:8,2 |"
        " dep:capacitors | tasks: have 6 Solder 1x Wire |"
        " rewards: 4 Solder 1x Wire |"
        " desc: Mix tin and lead dust into solder dust, smelt it, then cut "
        "the ingot into 1x wire. This is what holds the circuit together.");

  quest("ulv_circuit | ULV Circuit | icon:ULV Circuit | pos:9,2 | scale:1.4 |"
        " dep:solder_wire | tasks: have 1 ULV Circuit |"
        " rewards: 1 ULV Mystery Box |"
        " desc: Put it all together: circuit board, 2 resistors, 2 capacitors, "
        "and 6 solder wires. First real circuit done.");
}
