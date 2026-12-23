#include "quests.h"

QUEST_CHAPTER(StartQuests, "start", "Introduction", "Oak Log", VOLT_ULV) {
  quest("intr | Introduction | icon:Oak Log | pos:2,2 | tasks: check |"
        " rewards: 1 ULV Mystery Box |"
        " desc: Welcome to Providence, an automation game."
        " Everything beyond the basics is unlocked by Science: craft a science"
        " pack, then use it to raise your tech tier."
        " Explore the world for ore veins and gas nodes, automate what you can,"
        " and climb from ULV all the way to MAX.");

  quest("tech | Tech Tiers | icon:LV Science | pos:2,1 | dep:intr |"
        " tasks: check | rewards: 1 ULV Mystery Box |"
        " desc: Your tech tier rises when you use a Science pack."
        " Recipes and items stay hidden until your tier reaches them."
        " Voltage tiers are separate and each one quadruples power:"
        " ULV 2 EU/t, LV 8, MV 32, and so on up to MAX."
        " If you are familier with gt style energy you will feel right at home"
        " Each Science requires the past one to encourage full automation");

  quest("controls | Controls | icon:Chest | pos:3,1 | dep:intr |"
        " tasks: check | rewards: 1 ULV Mystery Box |"
        " desc: WASD move. Space jump. Shift sprint. Ctrl sneak."
        " E inventory. Q drop. 1-9 hotbar. Scroll Wheel also moves between hotbar slots."
        " All bindings can be changed in Pause -> Controls.");

  quest("items | Item List | icon:Crafting Table | pos:3,2 | dep:intr |"
        " tasks: check | rewards: 1 ULV Mystery Box |"
        " desc: The right list shows items in your tech tier,"
        " bottom two rows is history, left"
        " bookmarks. Hover an item and press A to bookmark it."
        " Alt+wheel changes count by 1; Ctrl+Alt+wheel by 64.");

  quest("mouse | Mouse | icon:Stick | pos:3,3 | dep:intr | tasks: check |"
        " rewards: 1 ULV Mystery Box |"
        " desc: LMB pick/place. RMB split/one. Double-click collect."
        " LMB drag distribute. RMB drag one per slot. Shift+click quick move."
        " Shift+LMB sweep. Middle sort."
        " Hold Alt+RMB on machines to bulk input; release Alt.");

  quest("recipes | Recipe View | icon:Crafting Table | pos:2,3 | dep:intr |"
        " tasks: check | rewards: 1 ULV Mystery Box |"
        " desc: R recipe. U uses. Click items to walk the chain."
        " Shift+R/Shift+U history. C pulls recipe items."
        " Shift+C pulls all. + fills the machine from inventory.");

  quest("nearby | Nearby Storage | icon:Chest | pos:1,3 | dep:intr |"
        " tasks: check | rewards: 1 ULV Mystery Box |"
        " desc: C on a block pulls it to hotbar. C on an item pulls it."
        " P pushes hovered item. Ctrl+P pushes stack."
        " Ctrl+LMB bulk-extracts outputs. Alt+LMB extracts inputs too.");

  quest("chains | Craft Chains | icon:ULV Circuit | pos:1,2 | dep:intr |"
        " tasks: check | rewards: 1 ULV Mystery Box |"
        " desc: Alt over a bookmarked item shows raw cost; bookmark count is"
        " amount. Ctrl+Alt+C chain crafts. Ctrl+Shift+C pulls chain from"
        " nearby. Ctrl+Shift+P pulls then crafts.");
}
