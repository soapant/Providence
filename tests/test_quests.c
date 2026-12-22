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
  quest("qt_a | Graph A | icon:Quest Test A | tasks: have 1 Quest Test A");
  quest("qt_b | Graph B | icon:Quest Test A | dep:qt_a |"
        " tasks: have 1 Quest Test A");
  quest("qt_c | Graph C | icon:Quest Test A | dep:qt_a |"
        " tasks: have 1 Quest Test A");
  quest("qt_d | Graph D | icon:Quest Test A | dep:qt_b,qt_c |"
        " tasks: have 1 Quest Test A");
  quest("qt_check | Checkbox | icon:Quest Test A | pos:5,0 |"
        " tasks: check");
  quest("qt_pos | Positioned | icon:Quest Test A | pos:5,1 |"
        " tasks: have 1 Quest Test A");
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

  {
    int chapterIdx = Quests_ByIndex(have)->chapter;
    QuestGraphNode nodes[64];
    int n = Quests_LayoutChapter(chapterIdx, nodes, 64);
    assert(n >= 6);
    int ia = Quests_FindIndex("qt_a");
    int ib = Quests_FindIndex("qt_b");
    int ic = Quests_FindIndex("qt_c");
    int id = Quests_FindIndex("qt_d");
    int na = Quests_NodeForQuest(nodes, n, ia);
    int nb = Quests_NodeForQuest(nodes, n, ib);
    int nc = Quests_NodeForQuest(nodes, n, ic);
    int nd = Quests_NodeForQuest(nodes, n, id);
    assert(na >= 0 && nb >= 0 && nc >= 0 && nd >= 0);
    assert(nodes[nb].x > nodes[na].x);
    assert(nodes[nc].x == nodes[nb].x);
    assert(nodes[nd].x > nodes[nb].x && nodes[nd].x > nodes[nc].x);
    assert(nodes[nb].y != nodes[nc].y);
    for (int i = 0; i < n; i++)
      for (int j = i + 1; j < n; j++)
        assert(nodes[i].x != nodes[j].x || nodes[i].y != nodes[j].y);
    QuestGraphNode again[64];
    int n2 = Quests_LayoutChapter(chapterIdx, again, 64);
    assert(n2 == n);
    for (int i = 0; i < n; i++)
      assert(again[i].x == nodes[i].x && again[i].y == nodes[i].y);
    assert(Quests_NodeForQuest(nodes, n, Quests_Count() + 100) == -1);
  }

  {
    int check = Quests_FindIndex("qt_check");
    int posQuest = Quests_FindIndex("qt_pos");
    assert(check >= 0 && posQuest >= 0);
    Quests_Evaluate(&game);
    assert(!Quests_IsCompleted(w, check));
    assert(!Quests_CanClaim(&game, check, 0));
    assert(!Quests_TaskChecked(w, check, 0));
    assert(Quests_SetTaskChecked(&game, check, 0, true));
    Quests_Evaluate(&game);
    assert(Quests_TaskChecked(w, check, 0));
    assert(Quests_IsCompleted(w, check));
    assert(Quests_CanClaim(&game, check, 0));
    QuestGraphNode nodes[64];
    int n = Quests_LayoutChapter(Quests_ByIndex(check)->chapter, nodes, 64);
    int nc = Quests_NodeForQuest(nodes, n, check);
    int np = Quests_NodeForQuest(nodes, n, posQuest);
    assert(nc >= 0 && np >= 0);
    assert(nodes[nc].x == 5 * 72 && nodes[nc].y == 0);
    assert(nodes[np].x == 5 * 72 && nodes[np].y == 56);
  }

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
  assert(Quests_TaskChecked(w, Quests_FindIndex("qt_check"), 0));
  free(data);

  World_Unload(w);
  printf("ok\n");
  return 0;
}
