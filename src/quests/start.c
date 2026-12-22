#include "quests.h"

QUEST_CHAPTER(StartQuests, "start", "Getting Started", "Oak Log", VOLT_ULV) {
  quest("first_steps | First Steps | icon:Oak Log |"
        " tasks: have 1 Oak Log |"
        " rewards: 8 Paper |"
        " desc: Gather wood and open this book with ~.");
  quest("first_ore | Find Iron Ore | icon:Raw Iron Ore | dep:first_steps |"
        " tasks: have 1 Raw Iron Ore |"
        " rewards: 8 Tin Ingot |"
        " desc: Mine an iron ore vein.");
}
