#include "quests.h"

QUEST_CHAPTER(StartQuests, "start", "Introduction", "Oak Log", VOLT_ULV) {
  quest("intr | Introduction | icon:Oak Log | pos:2,2 | tasks: check |"
        " rewards: 1 ULV Mystery Box |"
        " desc: Welcome to Providence, an automation game."
        " You build and feed machines."
        " Past the basics, everything unlocks through Science: craft a science"
        " pack, then use it to raise your tech tier."
        " Mine exposed ore veins and collect gas nodes at the start, automate "
        "everything, and climb"
        " from ULV to MAX and through Providence's custom machinery.");

  quest("tech | Tech Tiers | icon:LV Science | pos:2,1 | dep:intr |"
        " tasks: check | rewards: 1 ULV Mystery Box |"
        " desc: Using a Science pack raises your tech tier."
        " Items and recipes stay hidden until your tier reaches them."
        " Voltage is a separate ladder and quadruples each tier: ULV 2 EU/t,"
        " LV 8, MV 32, up to MAX. GT-style energy will feel familiar."
        " Each science pack needs the previous one, so automation is "
        "encouraged.");

  quest("controls | Controls | icon:Crate | pos:3,1 | dep:intr |"
        " tasks: check | rewards: 1 ULV Mystery Box |"
        " desc: WASD move. Space jump. Shift sprint. Ctrl sneak."
        " E inventory. Q drop. 1-9 hotbar; the scroll wheel cycles it too."
        " Rebind everything in Pause -> Controls.");

  quest("items | Item List | icon:Oak Planks | pos:3,2 | dep:intr |"
        " tasks: check | rewards: 1 ULV Mystery Box |"
        " desc: The list on the right shows items at your tech tier."
        " The bottom two rows are your history; the left side holds bookmarks."
        " Hover an item and press A to bookmark it."
        " Alt+wheel changes the count by 1, Ctrl+Alt+wheel by 64.");

  quest("mouse | Mouse | icon:Stick | pos:3,3 | dep:intr | tasks: check |"
        " rewards: 1 ULV Mystery Box |"
        " desc: LMB picks or places. RMB splits or places one."
        " Double-click collects. LMB drag spreads the stack; RMB drag places"
        " one per slot. Shift+click quick-moves. Shift+LMB sweeps."
        " Middle-click sorts. Hold Alt+RMB on a machine to bulk-insert, and"
        " release Alt when done.");

  quest("recipes | Recipe View | icon:Oak Planks | pos:2,3 | dep:intr |"
        " tasks: check | rewards: 1 ULV Mystery Box |"
        " desc: R shows recipes. U shows uses. Click an item to walk the chain."
        " Shift+R and Shift+U walk history."
        " C pulls the recipe's items from nearby storage; Shift+C pulls"
        " everything. + fills the machine from your inventory.");

  quest("nearby | Nearby Storage | icon:Crate | pos:1,3 | dep:intr |"
        " tasks: check | rewards: 1 ULV Mystery Box |"
        " desc: C on the targeted block pulls its item to your hotbar."
        " C on a hovered item pulls that item."
        " P pushes the hovered item; Ctrl+P pushes the stack."
        " Ctrl+LMB bulk-extracts outputs; Alt+LMB also bulk-extracts inputs.");

  quest("chains | Craft Chains | icon:ULV Circuit | pos:1,2 | dep:intr |"
        " tasks: check | rewards: 1 ULV Mystery Box |"
        " desc: Alt over a bookmarked item shows its raw cost; the bookmark"
        " count is the amount. Ctrl+Alt+C crafts the chain."
        " Ctrl+Shift+C pulls the chain from nearby storage."
        " Ctrl+Shift+P pulls, then crafts.");

  quest("ideo | Ideology | icon:Glass | pos:1,1 | dep:intr |"
        " tasks: check | rewards: 1 ULV Mystery Box |"
        " desc: Automation is the entire game. "
        "Heavily inspired by GT: New Horizons and Factorio's Pyanodons, "
        "this isn't a Minecraft clone it strips away the unnecessary clutter "
        "(redstone, tool tiers, day/night cycles, enemies, and hunger) "
        "to go all in on factory building. "
        "Built for deeper complexity than both GTNH and Pyanodons, "
        "with modern QoL and native performance so you can scale as big as you "
        "want.");
}
