#include "quests.h"

QUEST_CHAPTER(ULVQuests, "ulv", "ULV: The Beginning", "ULV Circuit", VOLT_ULV) {
  quest("starter_kit | Starter Supplies | icon:Pickaxe | pos:0,2 |"
        " tasks: check | rewards: 16 Oak Log |"
        " desc: The world is a flat stone plane with exposed ore deposits."
        " You start with a Pickaxe and 4 Oak Logs. Use the pickaxe to"
        " mine stone and the logs for the first wood crafts.");

  quest("planks | Planks and Sticks | icon:Oak Planks | pos:1,2 |"
        " dep:starter_kit | tasks: have 8 Oak Planks; have 4 Stick |"
        " rewards: 16 Oak Planks |"
        " desc: Turn your starter logs into planks, then use 2 planks for"
        " sticks. Keep 8 planks for the quest. The 3x3 crafting grid is right"
        " in your inventory (E), no crafting table block needed.");

  quest("stone_age | Stone and Fire | icon:Furnace | pos:2,2 | scale:1.2 |"
        " dep:planks | tasks: have 1 Furnace |"
        " rewards: 16 Cobblestone |"
        " desc: Use the starter Pickaxe to mine 8 Cobblestone from the"
        " stone plane, then craft a furnace. The furnace smelts 3 raw ore into"
        " 1 ingot.");

  quest("ore_veins | Ore Veins | icon:Copper Ingot | pos:3,2 | scale:1.1 |"
        " dep:stone_age | tasks: have 1 Copper Ingot; have 1 Tin Ingot;"
        " have 1 Lead Ingot | rewards: 8 Copper Ingot; 4 Tin Ingot; 4 Lead "
        "Ingot |"
        " desc: Ores form exposed veins and mounds on the stone plane. Break"
        " a vein block to get ore, and the vein doesn't run out. Smelt up some"
        " copper, tin, and lead. If you don't want to explore, the Optional"
        " chapter has repeatable quests for ore blocks.");

  quest("hammer | Hammer | icon:Copper Hammer | pos:4,0 |"
        " dep:ore_veins | tasks: have 1 tag:tool:hammer |"
        " rewards: 4 Copper Ingot |"
        " desc: Make a hammer from ingots and a stick. You'll use it to make "
        "plates, foil, and to crush some ores by hand.");

  quest("wire_cutter | Wire Cutter | icon:Copper Wire Cutter | pos:4,2 |"
        " dep:ore_veins | tasks: have 1 tag:tool:wire_cutter |"
        " rewards: 4 Copper Ingot |"
        " desc: Make wire cutters from ingots and sticks. They turn ingots "
        "into wire, which shows up in a lot of early recipes.");

  quest("mortar | Mortar | icon:Copper Mortar | pos:4,4 |"
        " dep:ore_veins | tasks: have 1 tag:tool:mortar |"
        " rewards: 4 Copper Ingot |"
        " desc: Make a mortar. It grinds soft materials into dust, which is "
        "how you get things like wood dust and resin.");

  quest(
      "solder_ingot | Solder Ingot | icon:Solder Ingot | pos:5,0 |"
      " dep:hammer,ore_veins | tasks: have 1 Solder Ingot |"
      " rewards: 4 Solder Ingot |"
      " desc: Hammer tin and lead into dust, mix 4 tin dust with 2 lead dust "
      "to make solder dust, then smelt it in the furnace for a solder ingot.");

  quest("wood_dust | Wood Dust | icon:Wood Dust | pos:5,4 |"
        " dep:mortar,starter_kit | tasks: have 1 Wood Dust |"
        " rewards: 8 Wood Dust |"
        " desc: Put a log in the crafting grid with your mortar to grind it "
        "into wood dust. Keep the mortar around, you'll grind the dust again "
        "for resin.");

  quest("circuit_board | Circuit Board | icon:Circuit Board | pos:6,1 |"
        " dep:hammer,wire_cutter,resin | tasks: have 1 Circuit Board |"
        " rewards: 4 Copper 2x Wire |"
        " desc: Cut copper into 2x wire and combine it with resin to make a "
        "circuit board. This is the base every circuit is built on.");

  quest("solder_wire | Solder Wire | icon:Solder 1x Wire | pos:6,2 |"
        " dep:solder_ingot,wire_cutter | tasks: have 6 Solder 1x Wire |"
        " rewards: 4 Solder 1x Wire |"
        " desc: Cut solder ingots into 1x wire with the wire cutter. This is "
        "what holds the circuit together.");

  quest("resin | Resin | icon:Resin | pos:6,3 |"
        " dep:wood_dust | tasks: have 1 Resin |"
        " rewards: 4 Resin |"
        " desc: Mortar wood dust down one more time to make resin. It shows up "
        "in circuit boards, capacitors, and a few other coated parts.");

  quest("resistors | Resistors | icon:Resistor | pos:7,0 |"
        " dep:circuit_board,wire_cutter | tasks: have 2 Resistor |"
        " rewards: 2 Resistor |"
        " desc: Resistors are carbon dust plus copper 1x wire. You can get "
        "carbon dust by hammering raw carbon ore.");

  quest("capacitors | Capacitors | icon:Capacitor | pos:7,3 |"
        " dep:hammer,resin | tasks: have 2 Capacitor |"
        " rewards: 2 Capacitor |"
        " desc: Capacitors need tin foil and a bit of resin. Hammer a tin "
        "ingot into a plate, then hammer the plate into foil.");

  quest("ulv_circuit | ULV Circuit | icon:ULV Circuit | pos:8,2 | scale:1.4 |"
        " dep:resistors,capacitors,solder_wire,circuit_board | tasks: have 1 "
        "ULV Circuit |"
        " rewards: 1 ULV Mystery Box |"
        " desc: Put it all together: circuit board, 2 resistors, 2 capacitors, "
        "and 6 solder wires. First real circuit done.");
}
