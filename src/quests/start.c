#include "quests.h"

QUEST_CHAPTER(StartQuests, "start", "Introduction", "Oak Log", VOLT_ULV) {
  quest("intr | Introduction | icon:Oak Log | pos:0,1 | tasks: check |"
        " rewards: 1 ULV Mystery Box |"
        " desc: Welcome to Providence, an automation game."
        " Everything beyond the basics is unlocked by Science: craft a science"
        " pack, then use it to raise your tech tier."
        " Explore the world for ore veins and gas nodes, automate what you can,"
        " and climb from ULV all the way to MAX.");

  quest("tech | Tech Tiers | icon:LV Science | pos:0,0 | tasks: check |"
        " rewards: 1 ULV Mystery Box |"
        " desc: Your tech tier rises when you use a Science pack."
        " Recipes and items stay hidden until your tier reaches them."
        " Voltage tiers are separate and each one quadruples power:"
        " ULV 2 EU/t, LV 8, MV 32, and so on up to MAX."
        " If you are familier with gt style energy you will feel right at home"
        " Each Science requires the past one to encourage full automation");
}
