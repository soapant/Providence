#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "quests.h"
#include "world.h"
#include "items.h"
#include "registry_cook.h"

static void QueueItem(const char *name) {
  ItemDef def = {0};
  def.name = name;
  def.displayName = name;
  def.icon = "";
  def.maxStack = 64;
  def.type = ITEM_TYPE_MATERIAL;
  Item_Register(def);
}

QUEST_CHAPTER(QuestTestChapter, "quest_test", "Quest Test", "Quest Test A",
              VOLT_ULV) {
  quest("qt_have | Have A | icon:Quest Test A |"
        " tasks: have 5 Quest Test A | rewards: 2 Quest Test B");
  quest("qt_consume | Consume A | icon:Quest Test A | dep:qt_have |"
        " tasks: have 2 Quest Test B ; consume 3 Quest Test A |"
        " rewards: choice 1 Quest Test C, 1 Quest Test B");
}

QUEST_CHAPTER(QuestTestLvChapter, "quest_test_lv", "Quest Test LV",
              "Quest Test A", VOLT_LV) {
  quest("qt_lv | LV Quest | icon:Quest Test A |"
        " tasks: have 1 Quest Test A | rewards: 1 Quest Test B");
}

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  QueueItem("Quest Test A");
  QueueItem("Quest Test B");
  QueueItem("Quest Test C");
  GameState game = {0};
  RegistryCook_Disable();
  Game_Init(&game);
  memset(game.mainInv, 0, sizeof(game.mainInv));

  ItemId a = Item_FromName("Quest Test A");
  ItemId b = Item_FromName("Quest Test B");
  ItemId c = Item_FromName("Quest Test C");
  assert(a != ITEM_NONE && b != ITEM_NONE && c != ITEM_NONE);

  int have = Quests_FindIndex("qt_have");
  int consume = Quests_FindIndex("qt_consume");
  int lvQuest = Quests_FindIndex("qt_lv");
  assert(have >= 0 && consume >= 0 && lvQuest >= 0);

  int chapter = Quests_ByIndex(have)->chapter;
  int lvChapter = Quests_ByIndex(lvQuest)->chapter;
  World *w = &game.world;
  assert(World_SetTechTier(w, VOLT_ULV));
  assert(Quests_ChapterVisible(w, Quests_ChapterByIndex(chapter)));
  assert(!Quests_ChapterVisible(w, Quests_ChapterByIndex(lvChapter)));
  assert(World_SetTechTier(w, VOLT_LV));
  assert(Quests_ChapterVisible(w, Quests_ChapterByIndex(lvChapter)));
  assert(Quests_IsUnlocked(w, have));
  assert(!Quests_IsUnlocked(w, consume));

  game.mainInv[0] = (ItemStack){a, 5, {0, 0}};
  Quests_Evaluate(&game);
  assert(Quests_IsCompleted(w, have));
  assert(!Quests_Submit(&game, consume));
  assert(Quests_Claim(&game, have, 0));
  assert(!Quests_Claim(&game, have, 0));
  assert(Quests_HaveCount(game.mainInv, INV_SLOTS, b) == 2);
  assert(Quests_IsUnlocked(w, consume));

  game.mainInv[2] = (ItemStack){a, 3, {0, 0}};
  assert(Quests_Submit(&game, consume));
  assert(Quests_HaveCount(game.mainInv, INV_SLOTS, a) == 5);
  assert(Quests_IsCompleted(w, consume));
  assert(!Quests_Claim(&game, consume, 2));
  assert(Quests_Claim(&game, consume, 0));
  assert(Quests_HaveCount(game.mainInv, INV_SLOTS, c) == 1);

  uint32_t len = 0;
  unsigned char *data = NULL;
  assert(Quests_SaveWrite(w, &len, &data, NULL));
  assert(len > 0 && data != NULL);
  int savedCount = w->questProgressCount;
  assert(savedCount > 0);
  w->questProgressCount = 0;
  assert(Quests_SaveRead(w, data, len, NULL));
  assert(w->questProgressCount == savedCount);
  assert(Quests_IsCompleted(w, have) && Quests_IsCompleted(w, consume));
  assert(Quests_IsClaimed(w, have) && Quests_IsClaimed(w, consume));
  free(data);

  World_Unload(w);
  printf("ok\n");
  return 0;
}
