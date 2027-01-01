#pragma once
#include "energy_tier.h"
#include "game.h"
#include "module_init.h"
#include <stdbool.h>
#include <stdint.h>

#define QUEST_ID_MAX 32
#define QUEST_NAME_MAX 64
#define QUEST_DESC_MAX 1024
#define QUEST_MAX_TASKS 8
#define QUEST_MAX_REWARDS 8
#define QUEST_MAX_DEPS 8
#define QUEST_CHOICE_MAX 8

enum { QUEST_TASK_HAVE = 0, QUEST_TASK_CONSUME = 1, QUEST_TASK_CHECKBOX = 2 };

enum { QUEST_REWARD_ITEM = 0, QUEST_REWARD_CHOICE = 1 };

enum { QUEST_PROGRESS_DONE = 1, QUEST_PROGRESS_CLAIMED = 2 };

typedef struct {
  uint8_t type;
  ItemId item;
  char tag[32];
  double count;
} QuestTask;

typedef struct {
  uint8_t type;
  int optionCount;
  ItemId options[QUEST_CHOICE_MAX];
  double optionCounts[QUEST_CHOICE_MAX];
} QuestReward;

typedef struct {
  char id[QUEST_ID_MAX];
  char name[QUEST_NAME_MAX];
  char desc[QUEST_DESC_MAX];
  ItemId icon;
  int chapter;
  uint8_t minTier;
  int depCount;
  char depIds[QUEST_MAX_DEPS][QUEST_ID_MAX];
  int depIndex[QUEST_MAX_DEPS];
  int taskCount;
  QuestTask tasks[QUEST_MAX_TASKS];
  float posX, posY;
  bool hasPos;
  float scale;
  bool repeatable;
  float repeatCooldownSec;
  int rewardCount;
  QuestReward rewards[QUEST_MAX_REWARDS];
} Quest;

typedef struct {
  char id[QUEST_ID_MAX];
  char name[QUEST_NAME_MAX];
  char iconName[QUEST_NAME_MAX];
  ItemId icon;
  uint8_t minTier;
} QuestChapter;

typedef struct {
  int quest;
  int x, y;
} QuestGraphNode;

struct QuestProgress {
  char id[QUEST_ID_MAX];
  uint8_t flags;
  uint8_t choice;
  uint8_t checkedMask;
  uint64_t lastClaimTick;
};

void Quests_Init(void);
void Quests_InitRegistry(void);
void Quests_SetChapter(const char *id, const char *name, const char *icon,
                       VoltageTier minTier);
bool Quests_RegisterQuest(const char *str);

int Quests_ChapterCount(void);
const QuestChapter *Quests_ChapterByIndex(int index);
int Quests_Count(void);
const Quest *Quests_ByIndex(int index);
int Quests_FindIndex(const char *id);
int Quests_ChapterQuestCount(int chapter);
int Quests_LayoutChapter(int chapter, QuestGraphNode *out, int max);
int Quests_NodeForQuest(const QuestGraphNode *nodes, int count, int quest);

bool Quests_ChapterVisible(const struct World *world,
                           const QuestChapter *chapter);
bool Quests_IsUnlocked(const struct World *world, int quest);
bool Quests_IsCompleted(const struct World *world, int quest);
bool Quests_IsClaimed(const struct World *world, int quest);
bool Quests_TaskChecked(const struct World *world, int quest, int task);
bool Quests_SetTaskChecked(GameState *game, int quest, int task, bool checked);
bool Quests_CanClaim(GameState *game, int quest, int choice);
float Quests_RepeatCooldownRemaining(const struct World *world, int quest);

void Quests_Evaluate(GameState *game);
bool Quests_Submit(GameState *game, int quest);
bool Quests_Claim(GameState *game, int quest, int choice);
uint64_t Quests_HaveCount(const ItemStack *inv, int invCount, ItemId item);
uint64_t Quests_HaveCountTag(const ItemStack *inv, int invCount,
                             const char *tag);
uint64_t Quests_TaskHaveCount(const ItemStack *inv, int invCount,
                              const QuestTask *t);

int Quest_QueryPrint(const char *name);

bool Quests_SaveWrite(struct World *world, uint32_t *len, unsigned char **data,
                      void *ud);
bool Quests_SaveRead(struct World *world, const unsigned char *data,
                     uint32_t len, void *ud);

#define quest(str_) Quests_RegisterQuest(str_)

#define QUEST_CHAPTER(fn_, id_, name_, icon_, tier_)                           \
  static void fn_(void);                                                       \
  static void fn_##_register(void) {                                           \
    Quests_SetChapter((id_), (name_), (icon_), (tier_));                       \
    fn_();                                                                     \
  }                                                                            \
  REGISTER_MODULE(MODULE_PRIO_QUEST_CONTENT, fn_##_register);                  \
  static void fn_(void)
