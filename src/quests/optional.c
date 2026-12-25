#include "quests.h"

QUEST_CHAPTER(StartQuests, "optional", "Optional QOL", "Iron Ore", VOLT_ULV) {
    quest("opt_main | Optional | icon:Iron Ore | pos:0,0 | tasks: check |"
          " rewards: 1 ULV Mystery Box |"
          " desc: Optional quests for skipping the tedious parts of the game,"
          " like exploring for ores. Check them off to get starter ores and"
          " other useful supplies so you can focus on building and automating."
          " None of these are required.");
}
