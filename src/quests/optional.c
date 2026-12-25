#include "quests.h"

QUEST_CHAPTER(StartQuests, "optional", "Optional QOL", "Iron Ore", VOLT_ULV) {
  quest("opt_main | Optional | icon:Iron Ore | pos:2,2 | tasks: check |"
        " rewards: 1 ULV Mystery Box |"
        " desc: Some Optional checkbox quests if you dont want to do annoying parts of the game like exploring for ores.");
}
