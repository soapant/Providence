#pragma once
#include "deps/raylib.h"
#include <stdio.h>
#include "world.h"
#include "player.h"
#include "items.h"
#include "gui.h"
#include "input.h"

#define WIDTH 1920
#define HEIGHT 1080

typedef struct {
  Vector3 pos;
  Vector3 vel;
  ItemId id;
  uint64_t count;
  FluidStack fluid;
  uint16_t durability;
  uint32_t instanceId;
  float rot;
  float pickupDelay;
  bool active;
} DroppedItem;

#define RECIPE_VIEW_HISTORY_MAX 64

typedef struct RecipeViewEntry {
  ItemId item;
  FluidId fluid;
  int mode;
  int index;
  char machine[64];
} RecipeViewEntry;

typedef struct RecipeViewState {
  bool open;
  ItemId item;
  FluidId fluid;
  int index;
  int mode;
  char machine[64];
  RecipeViewEntry history[RECIPE_VIEW_HISTORY_MAX];
  int historyCount;
  int historyPos;
} RecipeViewState;

#define QUEST_TOAST_REWARD_MAX 256

typedef struct {
  char questName[64];
  char rewards[QUEST_TOAST_REWARD_MAX];
  float age;
  float hold;
  bool active;
} QuestToast;

typedef struct GameState {
  World world;
  Player player;
  int w;
  int h;
  bool hasTarget;
  Vector3 targetBlock;
  Vector3 targetNormal;
  int hotbarSlot;
  bool invOpen;
  bool guiOpen;
  bool quit;
  bool paused;
  int guiBlockX, guiBlockY, guiBlockZ;
  GuiScreen gui;
  char guiSearch[64];
  char guiSlotSearch[64];
  bool guiSearchActive;
  bool guiSearchTargetSlots;
  bool guiSearchSelectAll;
  int guiBookmarkScroll;
  int breakX, breakY, breakZ;
  float breakProgress;
  float placeCooldown;
  ItemStack mainInv[INV_SLOTS];
  ItemStack craftInv[9];
  ItemStack cursorStack;
  DroppedItem *drops;
  int dragBtn;
  int dragCount;
  ItemStack *dragStacks[128];
  ItemStack *dragOrigin;
  RecipeViewState recipeView;
  QuestToast questToast;
  bool skipMouseDelta;
  bool debugOverlay;
  bool debugDetailOverlay;
  float debugSaveMs;
  float debugMapMs;
  bool pauseSettingsOpen;
  int keybindCapture;
  int keybindScroll;
} GameState;

typedef bool (*KeybindFn)(GameState *game, void *user);

#define KEYBIND_CTX_WORLD (1u << 0)
#define KEYBIND_CTX_INVENTORY (1u << 1)

bool Input_RegisterKeybind(InputAction action, unsigned contexts, KeybindFn fn,
                           void *user);
void Game_EnterGuiMode(GameState *game);
void Game_LeaveGuiMode(GameState *game);
ItemStack *Game_FindInventoryStack(GameState *game, ItemId id);
ItemStack *Game_HeldStack(GameState *game);
bool Game_HoldingTag(GameState *game, const char *tag);

void Game_InitData(void);

typedef struct {
  uint64_t embeddedUs;
  uint64_t modulesUs;
  uint64_t itemsUs;
  uint64_t fluidsUs;
  uint64_t recipesUs;
  uint64_t techUs;
  uint64_t totalUs;
} GameInitDataStats;

const GameInitDataStats *Game_GetInitDataStats(void);
void Game_Init(GameState *game);

typedef struct {
  const char *path;
  const char *mode;
  const char *kind;
  const char *tier;
  const char *only;
  const char *name;
  const char *tag;
  const char *machine;
  const char *producedBy;
  const char *consumedBy;
  const char *format;
  const char *sort;
  bool desc;
  bool summary;
  bool includeExempt;
  bool recipeIds;
  int usesRecipes;
  int producerRecipes;
  int consumerRecipes;
  int minUses;
  int maxUses;
  int limit;
} GameDumpOptions;

bool Game_DumpData(const char *path);
bool Game_DumpDataFiltered(const GameDumpOptions *opts);
int Game_CheckData(FILE *out);
int Game_CheckSelfInput(FILE *out);
int Game_CheckChainTier(FILE *out, int targetTier, char **targets,
                        int targetCount);
void Game_CheckFilterArg(const char *arg);
bool Game_CheckIsLoose(void);
void Game_DropGuiStack(struct GameState *game, ItemStack *stack, bool whole);
void Game_UpdateDrops(GameState *game, float dt);
void Game_Update(GameState *game);
void Game_Draw2D(GameState *game);
void Game_Draw3D(GameState *game);
void Game_Shutdown(GameState *game);
