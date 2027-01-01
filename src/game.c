#include "game.h"
#include "commands.h"
#include "minimap.h"
#include "stats.h"
#include "stats_panel.h"
#include "gui.h"
#include "ui_inventory.h"
#include "block.h"
#include "colorful.h"
#include "world.h"
#include "items.h"
#include "recipes.h"
#include "machines.h"
#include "block_keys.h"
#include "fluids.h"
#include "capability.h"
#include "multiblock.h"
#include "tech.h"
#include "world_internal.h"
#include "ore_gen.h"
#include "gas_gen.h"
#include "science.h"
#include "quests.h"
#include "quest_screen.h"
#include "deps/stb_ds.h"
#include "module_init.h"
#include "region_select.h"
#include "input.h"
#include "hologram.h"
#include "atlas_bake.h"
#include "embedded_assets.h"
#include "registry_cook.h"
#include "platform.h"
#include "deps/raymath.h"

bool g_bakeAtlasMode = false;
bool g_deferTextureUploads = false;
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <time.h>

#define SAVE_PATH "world.save"

static float lastSaveTime = 0.0f;
static uint64_t lastSavedEdits = 0;
static uint64_t lastSavedStateChanges = 0;
static ItemStack lastMainInv[INV_SLOTS];
static ItemStack lastCraftInv[9];
static ItemStack lastCursor;
static int lastHotbar = 0;
static Vector3 lastSavedPos = {0};
static float lastSavedYaw = 0.0f;
static float lastSavedPitch = 0.0f;
static bool saveSnapshotValid = false;

static bool SameStack(ItemStack a, ItemStack b) {
  return a.id == b.id && a.count == b.count && a.fluid.id == b.fluid.id &&
         a.fluid.amount == b.fluid.amount;
}

static bool Game_SaveDirty(GameState *game) {
  if (!saveSnapshotValid)
    return true;
  if (game->world.editCounter != lastSavedEdits)
    return true;
  if (game->world.stateChanges != lastSavedStateChanges)
    return true;
  if (game->hotbarSlot != lastHotbar)
    return true;
  if (!SameStack(game->cursorStack, lastCursor))
    return true;
  for (int i = 0; i < INV_SLOTS; i++)
    if (!SameStack(game->mainInv[i], lastMainInv[i]))
      return true;
  for (int i = 0; i < 9; i++)
    if (!SameStack(game->craftInv[i], lastCraftInv[i]))
      return true;
  Vector3 p = game->player.camera.position;
  if (p.x != lastSavedPos.x || p.y != lastSavedPos.y || p.z != lastSavedPos.z)
    return true;
  if (game->player.yaw != lastSavedYaw || game->player.pitch != lastSavedPitch)
    return true;
  return false;
}

static void Game_SaveSnapshot(GameState *game) {
  lastSavedEdits = game->world.editCounter;
  lastSavedStateChanges = game->world.stateChanges;
  lastHotbar = game->hotbarSlot;
  lastCursor = game->cursorStack;
  memcpy(lastMainInv, game->mainInv, sizeof(lastMainInv));
  memcpy(lastCraftInv, game->craftInv, sizeof(lastCraftInv));
  lastSavedPos = game->player.camera.position;
  lastSavedYaw = game->player.yaw;
  lastSavedPitch = game->player.pitch;
  saveSnapshotValid = true;
  lastSaveTime = GetTime();
}

static Shader fogShader;
static int fogLocViewPos;
static int fogLocFogStart;
static int fogLocFogEnd;
static bool fogReady = false;

static void Game_EnsureFogShader(void) {
  if (fogReady)
    return;
  fogShader = LoadShader("assets/shaders/fog.vs", "assets/shaders/fog.fs");
  fogLocViewPos = GetShaderLocation(fogShader, "viewPos");
  fogLocFogStart = GetShaderLocation(fogShader, "fogStart");
  fogLocFogEnd = GetShaderLocation(fogShader, "fogEnd");
  Vector4 fogColor = {0.78f, 0.78f, 0.78f, 1.0f};
  SetShaderValue(fogShader, GetShaderLocation(fogShader, "fogColor"), &fogColor,
                 SHADER_UNIFORM_VEC4);
  fogReady = true;
}

static void Game_Autosave(GameState *game) {
  if (!Game_SaveDirty(game)) {
    lastSaveTime = GetTime();
    return;
  }
  uint64_t start = Platform_NowMicros();
  bool saved =
      World_Save(&game->world, game->player.camera.position, game->player.yaw,
                 game->player.pitch, SAVE_PATH, game->mainInv, INV_SLOTS,
                 game->craftInv, 9, &game->cursorStack, game->hotbarSlot);
  game->debugSaveMs = (float)(Platform_NowMicros() - start) / 1000.0f;
  if (saved) {
    Game_SaveSnapshot(game);
  } else {
    TraceLog(LOG_WARNING, "[save] failed to save %s", SAVE_PATH);
  }
}

static DroppedItem *GameAllocDrop(GameState *game) {
  int n = (int)arrlen(game->drops);
  for (int i = 0; i < n; i++)
    if (!game->drops[i].active)
      return &game->drops[i];
  DroppedItem empty = {0};
  arrpush(game->drops, empty);
  return &game->drops[arrlen(game->drops) - 1];
}

static void GameSpawnDrop(World *world, Vector3 pos, ItemId id, int count,
                          void *ctx) {
  (void)world;
  GameState *game = (GameState *)ctx;
  if (id == ITEM_NONE || count <= 0)
    return;
  Vector3 vel = (Vector3){0.0f, 3.0f, 0.0f};
  DroppedItem *d = GameAllocDrop(game);
  d->pos = pos;
  d->vel = vel;
  d->id = id;
  d->count = (uint64_t)count;
  d->fluid = (FluidStack){0};
  d->durability = 0;
  d->instanceId = 0;
  d->rot = 0.0f;
  d->pickupDelay = 0.5f;
  d->active = true;
}

static GameInitDataStats initDataStats;

void Game_InitData(void) {
  uint64_t t0 = Platform_NowMicros();
  EmbeddedAssets_EnsureExtracted();
  uint64_t t1 = Platform_NowMicros();
  RegistryCook_TryLoadEmbedded();
  Module_InitAll();
  uint64_t t2 = Platform_NowMicros();
  bool cooked = RegistryCook_IsActive();
  if (cooked) {
    Machines_Init();
    if (!RegistryCook_LoadActive()) {
      cooked = false;
      TraceLog(LOG_WARNING,
               "[cook] failed to load cooked registries, falling back");
    }
  }
  if (!cooked) {
    Item_LoadOres("assets/item/ores");
    Item_LoadMisc("assets/item/misc");
    Item_LoadVoltageMaterials("assets/item/voltage_materials");
    Item_LoadTools("core/tools.json");
    Item_LoadManifest("core/items_data.json");
    Item_LoadVoltageParts("core/voltage_data.json");
    Item_LoadProvidence();
    Item_LoadDusts("core/dust_data.json");
    Item_InitRegistry();
  }
  uint64_t t3 = Platform_NowMicros();
  Item_BindUseHandlers();
  Fluid_InitRegistry();
  Fluid_LoadCoreData("core/fluid_data.json", "core/material_data.json");
  GasGen_LoadData("core/gas_nodes.json");
  Quests_InitRegistry();
  uint64_t t4 = Platform_NowMicros();
  if (!cooked) {
    Recipes_Init();
  }
  uint64_t t5 = Platform_NowMicros();
  Tech_Init();
  uint64_t t6 = Platform_NowMicros();
  initDataStats = (GameInitDataStats){
      .embeddedUs = t1 - t0,
      .modulesUs = t2 - t1,
      .itemsUs = t3 - t2,
      .fluidsUs = t4 - t3,
      .recipesUs = t5 - t4,
      .techUs = t6 - t5,
      .totalUs = t6 - t0,
  };
}

const GameInitDataStats *Game_GetInitDataStats(void) { return &initDataStats; }

static void GameInitDataThread(void *arg) {
  (void)arg;
  Game_InitData();
}

void Game_Init(GameState *game) {
  Stats_Init();
  g_deferTextureUploads = true;
  PlatformThread dataThread;
  bool threaded = PlatformThreadCreate(&dataThread, GameInitDataThread, NULL);
  InitWindow(WIDTH, HEIGHT, "Providence");
  Input_DisableExitKey();
  if (threaded)
    PlatformThreadJoin(dataThread);
  else
    Game_InitData();
  g_deferTextureUploads = false;
  Item_FlushPendingAtlas();
  Block_FlushPendingAtlas();
  Item_ApplyStackSize(0);
  game->h = HEIGHT;
  game->w = WIDTH;
  game->hotbarSlot = 0;
  game->invOpen = false;
  game->guiOpen = false;
  game->quit = false;
  GuiScreen_Init(&game->gui, 0, 0, 0, 0, NULL);
  memset(game->mainInv, 0, sizeof(game->mainInv));
  memset(game->craftInv, 0, sizeof(game->craftInv));
  memset(&game->cursorStack, 0, sizeof(game->cursorStack));
  game->drops = NULL;
  game->dragBtn = 0;
  game->dragCount = 0;
  memset(game->dragStacks, 0, sizeof(game->dragStacks));
  game->dragOrigin = NULL;
  game->recipeView.open = false;
  game->recipeView.item = 0;
  game->recipeView.fluid = FLUID_NONE;
  game->recipeView.machine[0] = '\0';
  game->recipeView.index = 0;
  game->recipeView.mode = 0;
  game->skipMouseDelta = false;
  game->pauseSettingsOpen = false;
  game->keybindCapture = -1;
  game->keybindScroll = 0;
  game->guiSearchSelectAll = false;
  game->guiSearch[0] = '\0';
  game->guiSlotSearch[0] = '\0';
  game->guiSearchActive = false;
  game->guiSearchTargetSlots = false;
  game->placeCooldown = 0.0f;
  Hologram_Clear();
  Ui_InitFont();
  uint64_t initialSeed = 0;
  bool saveExists = false;
  {
    FILE *probe = fopen(SAVE_PATH, "rb");
    if (probe != NULL) {
      saveExists = true;
      unsigned char hdr[20];
      if (fread(hdr, 1, sizeof(hdr), probe) == sizeof(hdr)) {
        uint32_t ver = 0;
        memcpy(&ver, hdr + 8, 4);
        if (ver >= 12)
          memcpy(&initialSeed, hdr + 12, 8);
      }
      fclose(probe);
    } else {
      struct timespec ts;
      clock_gettime(CLOCK_REALTIME, &ts);
      initialSeed = ((uint64_t)ts.tv_sec << 32) ^ (uint64_t)ts.tv_nsec ^
                    0x9E3779B97F4A7C15ULL;
      if (initialSeed == 0)
        initialSeed = 1;
    }
  }
  if (saveExists)
    World_InitDeferred(&game->world, initialSeed);
  else
    World_Init(&game->world, initialSeed);
  game->world.dropFn = GameSpawnDrop;
  game->world.dropCtx = game;
  World_SetPostTickHook(&game->world, Stats_PostTick, NULL);

  Input_ResetDefaults();
  Vector3 savedPos = {0};
  float yaw = 0.0f, pitch = 0.0f;
  bool hasSave = World_Load(&game->world, &savedPos, &yaw, &pitch, SAVE_PATH,
                            game->mainInv, INV_SLOTS, game->craftInv, 9,
                            &game->cursorStack, &game->hotbarSlot);

  if (!hasSave) {
    ItemId pickaxe = Item_FromName("Pickaxe");
    ItemId oakLog = Item_FromName("Oak Log");
    if (pickaxe != ITEM_NONE)
      game->mainInv[MAIN_INV_SLOTS] =
          (ItemStack){pickaxe, (U128)1, {0, 0}, 0, 0};
    if (oakLog != ITEM_NONE)
      game->mainInv[MAIN_INV_SLOTS + 1] =
          (ItemStack){oakLog, (U128)4, {0, 0}, 0, 0};
  }

  Player_Init(&game->player, &game->world);
  if (hasSave) {
    Player_SetPose(&game->player, savedPos, yaw, pitch);
  }
  Game_SaveSnapshot(game);
}

static void PauseMenuLayout(GameState *game, Rectangle *resume,
                            Rectangle *settings, Rectangle *saveExit) {
  int bw = 320, bh = 56, gap = 16;
  int cx = game->w / 2, cy = game->h / 2;
  int total = 3 * bh + 2 * gap;
  int y = cy - total / 2 + 20;
  *resume = (Rectangle){(float)(cx - bw / 2), (float)y, (float)bw, (float)bh};
  *settings = (Rectangle){(float)(cx - bw / 2), (float)(y + bh + gap),
                          (float)bw, (float)bh};
  *saveExit = (Rectangle){(float)(cx - bw / 2), (float)(y + 2 * (bh + gap)),
                          (float)bw, (float)bh};
}

void Game_EnterGuiMode(GameState *game) {
  if (game == NULL)
    return;
  bool wasHidden = IsCursorHidden();
  Vector2 pos = wasHidden ? (Vector2){0, 0} : GetMousePosition();
  EnableCursor();
  if (!wasHidden)
    SetMousePosition((int)pos.x, (int)pos.y);
  game->skipMouseDelta = true;
}

void Game_LeaveGuiMode(GameState *game) {
  if (game == NULL)
    return;
  DisableCursor();
  GetMouseDelta();
  game->skipMouseDelta = true;
}

static void Game_Resume(GameState *game) {
  game->paused = false;
  Game_LeaveGuiMode(game);
}

typedef struct SettingsLayout {
  Rectangle panel;
  Rectangle list;
  Rectangle reset;
  Rectangle back;
} SettingsLayout;

typedef struct SettingsRow {
  Rectangle rect;
  int action;
  const char *header;
} SettingsRow;

#define SETTINGS_ROW_MAX 128

static void SettingsLayout_Make(GameState *game, SettingsLayout *sl) {
  int pw = game->w - 80;
  if (pw > 760)
    pw = 760;
  if (pw < 320)
    pw = 320;
  int ph = game->h - 80;
  if (ph > 640)
    ph = 640;
  if (ph < 260)
    ph = 260;
  int px = (game->w - pw) / 2;
  int py = (game->h - ph) / 2;
  sl->panel = (Rectangle){(float)px, (float)py, (float)pw, (float)ph};
  sl->list = (Rectangle){(float)(px + 16), (float)(py + 64), (float)(pw - 32),
                         (float)(ph - 128)};
  int bw = (pw - 48) / 2;
  sl->reset =
      (Rectangle){(float)(px + 16), (float)(py + ph - 52), (float)bw, 40.0f};
  sl->back = (Rectangle){(float)(px + 32 + bw), (float)(py + ph - 52),
                         (float)bw, 40.0f};
}

static float SettingsContentHeight(void) {
  float h = 0.0f;
  const char *last = NULL;
  for (int i = 0; i < Input_ActionCount(); i++) {
    const InputActionDef *d = Input_ActionDefAt(i);
    if (d == NULL || d->id == NULL || d->id[0] == '\0')
      continue;
    if (last == NULL || strcmp(last, d->category) != 0) {
      h += 28.0f;
      last = d->category;
    }
    h += 34.0f;
  }
  return h;
}

static void SettingsClampScroll(GameState *game, const SettingsLayout *sl) {
  float maxScroll = SettingsContentHeight() - sl->list.height;
  if (maxScroll < 0.0f)
    maxScroll = 0.0f;
  if (game->keybindScroll > (int)maxScroll)
    game->keybindScroll = (int)maxScroll;
  if (game->keybindScroll < 0)
    game->keybindScroll = 0;
}

static int SettingsBuildRows(GameState *game, const SettingsLayout *sl,
                             SettingsRow *rows, int max) {
  float y = sl->list.y - (float)game->keybindScroll;
  const char *last = NULL;
  int n = 0;
  for (int i = 0; i < Input_ActionCount(); i++) {
    const InputActionDef *d = Input_ActionDefAt(i);
    if (d == NULL || d->id == NULL || d->id[0] == '\0')
      continue;
    if (last == NULL || strcmp(last, d->category) != 0) {
      if (n < max)
        rows[n++] = (SettingsRow){
            {sl->list.x, y, sl->list.width - 10.0f, 28.0f}, -1, d->category};
      y += 28.0f;
      last = d->category;
    }
    if (n < max)
      rows[n++] = (SettingsRow){
          {sl->list.x, y, sl->list.width - 10.0f, 34.0f}, i, NULL};
    y += 34.0f;
  }
  return n;
}

static bool SettingsKeyIsCancel(int key) {
  return key != 0 && (key == Input_ActionPrimaryKey(INPUT_CANCEL) ||
                      key == Input_ActionSecondaryKey(INPUT_CANCEL));
}

static void Game_SettingsInput(GameState *game) {
  SettingsLayout sl;
  SettingsLayout_Make(game, &sl);
  if (game->keybindCapture >= 0) {
    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
      game->keybindCapture = -1;
      return;
    }
    int key = GetKeyPressed();
    if (key == 0)
      return;
    if (SettingsKeyIsCancel(key)) {
      game->keybindCapture = -1;
      return;
    }
    Input_SetBinding((InputAction)game->keybindCapture, key);
    game->keybindCapture = -1;
    return;
  }

  if (Input_ActionPressed(INPUT_CANCEL)) {
    game->pauseSettingsOpen = false;
    return;
  }
  float wheel = Ui_WheelMove();
  if (wheel != 0.0f) {
    game->keybindScroll -= (int)(wheel * 48.0f);
    SettingsClampScroll(game, &sl);
  }

  SettingsRow rows[SETTINGS_ROW_MAX];
  int rowCount = SettingsBuildRows(game, &sl, rows, SETTINGS_ROW_MAX);
  Vector2 m = GetMousePosition();
  if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
    for (int i = 0; i < rowCount; i++) {
      if (rows[i].action < 0 || !CheckCollisionPointRec(m, rows[i].rect) ||
          !CheckCollisionPointRec(m, sl.list))
        continue;
      Input_ResetBinding((InputAction)rows[i].action);
      return;
    }
  }
  if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    return;
  if (CheckCollisionPointRec(m, sl.reset)) {
    Input_ResetDefaults();
    return;
  }
  if (CheckCollisionPointRec(m, sl.back)) {
    game->pauseSettingsOpen = false;
    return;
  }
  for (int i = 0; i < rowCount; i++) {
    if (rows[i].action < 0 || !CheckCollisionPointRec(m, rows[i].rect) ||
        !CheckCollisionPointRec(m, sl.list))
      continue;
    game->keybindCapture = rows[i].action;
    return;
  }
}

static void Game_PauseMenuInput(GameState *game) {
  if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    return;
  Vector2 m = GetMousePosition();
  Rectangle resume, settings, saveExit;
  PauseMenuLayout(game, &resume, &settings, &saveExit);
  if (CheckCollisionPointRec(m, resume)) {
    Game_Resume(game);
  } else if (CheckCollisionPointRec(m, settings)) {
    game->pauseSettingsOpen = true;
    game->keybindCapture = -1;
    game->keybindScroll = 0;
  } else if (CheckCollisionPointRec(m, saveExit)) {
    Game_Autosave(game);
    game->quit = true;
  }
}

static void Game_SweepMergeInto(GameState *game, ItemStack *stack, int lo,
                                int hi, bool emptySlots) {
  for (int i = lo; i < hi && stack->count > 0; i++) {
    ItemStack *dst = &game->mainInv[i];
    if (emptySlots && !ItemStack_IsEmpty(dst))
      continue;
    if (!emptySlots && ItemStack_IsEmpty(dst))
      continue;
    ItemStack_MergeStack(dst, stack, UINT64_MAX);
  }
}

static void Game_AddStackToInventory(GameState *game, ItemStack *stack) {
  Game_SweepMergeInto(game, stack, MAIN_INV_SLOTS, INV_SLOTS, false);
  Game_SweepMergeInto(game, stack, 0, MAIN_INV_SLOTS, false);
  Game_SweepMergeInto(game, stack, MAIN_INV_SLOTS, INV_SLOTS, true);
  Game_SweepMergeInto(game, stack, 0, MAIN_INV_SLOTS, true);
}

static void Game_LootMachineOutputs(GameState *game, int bx, int by, int bz,
                                    bool includeInputs) {
  BlockId bid = (BlockId)World_GetBlock(&game->world, bx, by, bz);
  BlockType *bt = Block_GetType(bid);
  if (bt == NULL || bt->machineIndex < 0)
    return;
  const MachineDef *def = Machine_Get(bt->machineIndex);
  if (def == NULL || def->slots == NULL)
    return;
  for (int i = 0; i < def->slotCount; i++) {
    MachineSlotRole role = def->slots[i].role;
    if (role != MACHINE_SLOT_OUTPUT &&
        !(includeInputs && role == MACHINE_SLOT_INPUT))
      continue;
    ItemStack stack;
    if (!World_BlockStateGetSlot(&game->world, bx, by, bz, i, &stack) ||
        stack.count == 0)
      continue;
    ItemStack before = stack;
    Game_AddStackToInventory(game, &stack);
    if (stack.count != before.count)
      World_BlockStateSetSlot(&game->world, bx, by, bz, i, stack);
  }
}

static U128 Game_InsertIntoMachine(GameState *game, int bx, int by, int bz,
                                   U128 budget) {
  ItemStack *sel = Game_HeldStack(game);
  if (budget == 0 || sel->count == 0 || sel->id == ITEM_NONE)
    return 0;
  BlockId bid = (BlockId)World_GetBlock(&game->world, bx, by, bz);
  BlockType *bt = Block_GetType(bid);
  if (bt == NULL || bt->machineIndex < 0)
    return 0;
  const MachineDef *def = Machine_Get(bt->machineIndex);
  if (def == NULL || def->slots == NULL)
    return 0;
  uint64_t maxs = (uint64_t)ItemStack_Max(sel->id);
  U128 placedTotal = 0;
  U128 remaining = budget;
  for (int pass = 0; pass < 2 && remaining > 0; pass++) {
    for (int si = 0; si < def->slotCount && remaining > 0; si++) {
      if ((pass == 0) != (def->slots[si].acceptTag != NULL))
        continue;
      if (!Machine_SlotAccept(def, si, sel->id, remaining))
        continue;
      ItemStack cur = {0};
      if (!World_BlockStateGetSlot(&game->world, bx, by, bz, si, &cur))
        continue;
      if (cur.count == 0) {
        U128 take = remaining < maxs ? remaining : maxs;
        ItemStack placed = *sel;
        placed.count = take;
        World_BlockStateSetSlot(&game->world, bx, by, bz, si, placed);
        remaining -= take;
        placedTotal += take;
      } else if (cur.id == sel->id && cur.fluid.id == sel->fluid.id &&
                 cur.fluid.amount == sel->fluid.amount && cur.count < maxs) {
        U128 take = maxs - cur.count < remaining ? maxs - cur.count : remaining;
        if (!ItemStack_CanMerge(&cur, sel->id, take))
          continue;
        cur.count += take;
        World_BlockStateSetSlot(&game->world, bx, by, bz, si, cur);
        remaining -= take;
        placedTotal += take;
      }
    }
  }
  return placedTotal;
}

static int sweepCoords[512][3];
static int sweepCount = 0;
static bool sweepActive = false;

static int insertSweepCoords[512][3];
static int insertSweepCount = 0;
static bool insertSweepActive = false;

static int drainSweepCoords[512][3];
static int drainSweepCount = 0;
static bool drainSweepActive = false;

#define SWEEP_FADE_MAX 1024
#define SWEEP_FADE_HOLD 1.0
#define SWEEP_FADE_TIME 0.4

static int sweepFadeCoords[SWEEP_FADE_MAX][3];
static double sweepFadeStart[SWEEP_FADE_MAX];
static int sweepFadeKind[SWEEP_FADE_MAX];
static int sweepFadeCount = 0;

static void SweepFadeAdd(int x, int y, int z, int kind) {
  double now = GetTime();
  int w = 0;
  for (int i = 0; i < sweepFadeCount; i++) {
    if (now - sweepFadeStart[i] >= SWEEP_FADE_HOLD + SWEEP_FADE_TIME)
      continue;
    if (w != i) {
      sweepFadeCoords[w][0] = sweepFadeCoords[i][0];
      sweepFadeCoords[w][1] = sweepFadeCoords[i][1];
      sweepFadeCoords[w][2] = sweepFadeCoords[i][2];
      sweepFadeStart[w] = sweepFadeStart[i];
      sweepFadeKind[w] = sweepFadeKind[i];
    }
    w++;
  }
  sweepFadeCount = w;
  for (int i = 0; i < sweepFadeCount; i++) {
    if (sweepFadeCoords[i][0] == x && sweepFadeCoords[i][1] == y &&
        sweepFadeCoords[i][2] == z) {
      sweepFadeStart[i] = now;
      sweepFadeKind[i] = kind;
      return;
    }
  }
  if (sweepFadeCount >= SWEEP_FADE_MAX)
    return;
  int i = sweepFadeCount++;
  sweepFadeCoords[i][0] = x;
  sweepFadeCoords[i][1] = y;
  sweepFadeCoords[i][2] = z;
  sweepFadeStart[i] = now;
  sweepFadeKind[i] = kind;
}

static void Game_DistributeHotbarStack(GameState *game) {
  if (insertSweepCount <= 0)
    return;
  ItemStack *sel = Game_HeldStack(game);
  if (sel->count == 0 || sel->id == ITEM_NONE)
    return;
  U128 total = sel->count;
  U128 base = total / (U128)insertSweepCount;
  U128 extra = total % (U128)insertSweepCount;
  U128 placed = 0;
  for (int i = 0; i < insertSweepCount; i++) {
    U128 share = base + ((U128)i < extra ? 1 : 0);
    if (share == 0)
      continue;
    placed += Game_InsertIntoMachine(game, insertSweepCoords[i][0],
                                     insertSweepCoords[i][1],
                                     insertSweepCoords[i][2], share);
  }
  sel->count -= placed;
  if (sel->count == 0)
    *sel = (ItemStack){0};
}

static void Game_SpawnDrop(GameState *game, int bx, int by, int bz, ItemId id) {
  Vector3 pos = {(float)bx + 0.5f, (float)by + 0.5f, (float)bz + 0.5f};
  Vector3 vel = {0.0f, 3.0f, 0.0f};
  DroppedItem *d = GameAllocDrop(game);
  d->pos = pos;
  d->vel = vel;
  d->id = id;
  d->count = 1;
  d->fluid = (FluidStack){0};
  d->durability = 0;
  d->instanceId = 0;
  d->rot = 0.0f;
  d->pickupDelay = 0.5f;
  d->active = true;
}

static ItemId Game_OreDustFor(BlockType *bt) {
  const char *name = bt != NULL ? bt->dropItemName : NULL;
  if (name == NULL)
    return ITEM_NONE;
  size_t len = strlen(name);
  if (len <= 8 || strncmp(name, "Raw ", 4) != 0 ||
      strcmp(name + len - 4, " Ore") != 0)
    return ITEM_NONE;
  char dust[192];
  snprintf(dust, sizeof(dust), "%.*s Dust", (int)(len - 8), name + 4);
  return Item_FromName(dust);
}

static bool Game_BreakBlockAt(GameState *game, int bx, int by, int bz,
                              ItemStack *held, bool neighbor) {
  BlockId target = (BlockId)World_GetBlock(&game->world, bx, by, bz);
  if (target == BLOCK_AIR)
    return false;
  BlockType *bt = Block_GetType(target);
  if (bt == NULL || !World_TechUnlocked(&game->world, bt->minTier))
    return false;
  if (neighbor &&
      (bt->hardness <= 0.0f || bt->machine != NULL || bt->machineIndex >= 0))
    return false;
  BlockId dropBlock = bt->drop;
  ItemId dropItem = ITEM_NONE;
  if (bt->dropItemName != NULL) {
    if (bt->dropItemId == ITEM_NONE)
      bt->dropItemId = Item_FromName(bt->dropItemName);
    dropItem = bt->dropItemId;
    if (bt->dropChance < 100 && GetRandomValue(0, 99) >= bt->dropChance)
      dropItem = ITEM_NONE;
  } else if (dropBlock != BLOCK_AIR) {
    dropItem = Item_ForBlock(dropBlock);
  }
  World_SetBlock(&game->world, bx, by, bz, BLOCK_AIR);
  OreGenDepositInfo dep = {0};
  if (OreGen_FindDepositForBlock(target, &dep) && dep.infinite && !Item_HasTag(held->id, "ore_remover")) {
      World_ScheduleOreRegrow(&game->world, bx, by, bz, target);
  }
  ItemStack_Wear(held);
  if (dropItem != ITEM_NONE) {
    Game_SpawnDrop(game, bx, by, bz, dropItem);
    ItemId dust = Game_OreDustFor(bt);
    if (dust != ITEM_NONE) {
      if (GetRandomValue(1, 100) <= 10)
        Game_SpawnDrop(game, bx, by, bz, dropItem);
      if (GetRandomValue(1, 100) <= 5)
        Game_SpawnDrop(game, bx, by, bz, dropItem);
      if (GetRandomValue(1, 100) <= 20)
        Game_SpawnDrop(game, bx, by, bz, dust);
    }
  }
  return true;
}

typedef struct KeybindEntry {
  InputAction action;
  unsigned contexts;
  KeybindFn fn;
  void *user;
} KeybindEntry;

static KeybindEntry keybinds[32];
static int keybindCount = 0;

bool Input_RegisterKeybind(InputAction action, unsigned contexts, KeybindFn fn,
                           void *user) {
  if (fn == NULL || contexts == 0 || keybindCount >= 32)
    return false;
  keybinds[keybindCount++] = (KeybindEntry){action, contexts, fn, user};
  return true;
}

ItemStack *Game_FindInventoryStack(GameState *game, ItemId id) {
  if (game == NULL || id == ITEM_NONE)
    return NULL;
  for (int i = MAIN_INV_SLOTS; i < INV_SLOTS; i++)
    if (game->mainInv[i].id == id && game->mainInv[i].count > 0)
      return &game->mainInv[i];
  for (int i = 0; i < MAIN_INV_SLOTS; i++)
    if (game->mainInv[i].id == id && game->mainInv[i].count > 0)
      return &game->mainInv[i];
  return NULL;
}

ItemStack *Game_HeldStack(GameState *game) {
  if (game == NULL)
    return NULL;
  return &game->mainInv[MAIN_INV_SLOTS + game->hotbarSlot];
}

bool Game_HoldingTag(GameState *game, const char *tag) {
  ItemStack *held = Game_HeldStack(game);
  return held != NULL && held->count > 0 && held->id != ITEM_NONE &&
         Item_HasTag(held->id, tag);
}

static float VecAxis(Vector3 v, int axis) {
  return axis == 0 ? v.x : axis == 1 ? v.y : v.z;
}

static BlockDir FaceClickSide(Vector3 block, Vector3 normal, Vector3 origin,
                              Vector3 dir) {
  int axis = fabsf(normal.x) > 0.5f ? 0 : fabsf(normal.y) > 0.5f ? 1 : 2;
  float d = VecAxis(dir, axis);
  if (fabsf(d) < 1e-6f)
    return (BlockDir)-1;
  float plane =
      VecAxis(block, axis) + (VecAxis(normal, axis) > 0.0f ? 1.0f : 0.0f);
  float t = (plane - VecAxis(origin, axis)) / d;
  if (t < 0.0f)
    return (BlockDir)-1;
  int a = axis == 0 ? 1 : 0;
  int b = axis == 2 ? 1 : 2;
  float pa =
      (VecAxis(origin, a) + VecAxis(dir, a) * t - VecAxis(block, a)) * 2.0f -
      1.0f;
  float pb =
      (VecAxis(origin, b) + VecAxis(dir, b) * t - VecAxis(block, b)) * 2.0f -
      1.0f;
  const float inner = 2.0f / 3.0f;
  if (fabsf(pa) <= inner && fabsf(pb) <= inner)
    return (BlockDir)-1;
  int useAxis;
  float val;
  if (fabsf(pa) > fabsf(pb)) {
    useAxis = a;
    val = pa;
  } else {
    useAxis = b;
    val = pb;
  }
  int sign = val > 0.0f ? 1 : -1;
  if (useAxis == 0)
    return sign > 0 ? BLOCK_DIR_POS_X : BLOCK_DIR_NEG_X;
  if (useAxis == 1)
    return sign > 0 ? BLOCK_DIR_POS_Y : BLOCK_DIR_NEG_Y;
  return sign > 0 ? BLOCK_DIR_POS_Z : BLOCK_DIR_NEG_Z;
}

void Game_UpdateDrops(GameState *game, float dt) {
  for (int i = 0; i < arrlen(game->drops); i++) {
    if (!game->drops[i].active)
      continue;
    game->drops[i].vel.y -= 22.0f * dt;
    game->drops[i].pos =
        Vector3Add(game->drops[i].pos, Vector3Scale(game->drops[i].vel, dt));
    game->drops[i].rot += 150.0f * dt;
    int dbx = (int)floorf(game->drops[i].pos.x);
    int dby2 = (int)floorf(game->drops[i].pos.y);
    int dbz = (int)floorf(game->drops[i].pos.z);
    if (World_GetBlock(&game->world, dbx, dby2, dbz) != 0) {
      game->drops[i].pos.y = (float)dby2 + 1.0f + 0.15f;
    }
    int dby = (int)floorf(game->drops[i].pos.y - 0.15f);
    if (World_GetBlock(&game->world, dbx, dby, dbz) != 0) {
      game->drops[i].pos.y = (float)dby + 1.0f + 0.15f;
      game->drops[i].vel.y = 0.0f;
      game->drops[i].vel.x *= 0.85f;
      game->drops[i].vel.z *= 0.85f;
    }
    if (game->drops[i].pos.y < (float)(WORLD_HEIGHT_BASE + 1) + 0.15f) {
      game->drops[i].pos.y = (float)(WORLD_HEIGHT_BASE + 1) + 0.15f;
      game->drops[i].vel.y = 0.0f;
    }
    game->drops[i].pickupDelay -= dt;
    if (game->drops[i].pickupDelay > 0)
      continue;
    Vector3 d =
        Vector3Subtract(game->drops[i].pos, game->player.camera.position);
    float dist = Vector3Length(d);
    if (dist < 2.6f && fabsf(d.y) < 2.2f) {
      ItemId id = game->drops[i].id;
      FluidStack dfluid = game->drops[i].fluid;
      uint64_t remain = game->drops[i].count;
      uint64_t maxs = (uint64_t)ItemStack_Max(id);
      for (int pass = 0; pass < 2 && remain > 0; pass++) {
        int from = pass == 0 ? MAIN_INV_SLOTS : 0;
        int to = pass == 0 ? INV_SLOTS : MAIN_INV_SLOTS;
        for (int s2 = from; s2 < to && remain > 0; s2++) {
          if (game->mainInv[s2].id != id ||
              game->mainInv[s2].fluid.id != dfluid.id ||
              game->mainInv[s2].fluid.amount != dfluid.amount)
            continue;
          U128 room = game->mainInv[s2].count < maxs
                          ? (U128)maxs - game->mainInv[s2].count
                          : 0;
          uint64_t take = U128_ToU64(remain < room ? (U128)remain : room);
          game->mainInv[s2].count += take;
          remain -= take;
        }
      }
      for (int pass = 0; pass < 2 && remain > 0; pass++) {
        int from = pass == 0 ? MAIN_INV_SLOTS : 0;
        int to = pass == 0 ? INV_SLOTS : MAIN_INV_SLOTS;
        for (int s2 = from; s2 < to && remain > 0; s2++) {
          if (game->mainInv[s2].count != 0)
            continue;
          uint64_t take = remain < maxs ? remain : maxs;
          game->mainInv[s2] = (ItemStack){id, take, dfluid};
          game->mainInv[s2].durability = game->drops[i].durability;
          game->mainInv[s2].instanceId = game->drops[i].instanceId;
          remain -= take;
        }
      }
      game->drops[i].count = remain;
      if (remain == 0)
        game->drops[i].active = false;
    }
  }
}

void Game_Update(GameState *game) {
  Ui_WheelFrameReset();
  if (Input_ActionPressed(INPUT_DEBUG_OVERLAY))
    game->debugOverlay = !game->debugOverlay;
  if (Input_ActionPressed(INPUT_DEBUG_DETAIL)) {
    game->debugDetailOverlay = !game->debugDetailOverlay;
    game->world.profileTicks = game->debugDetailOverlay;
    if (game->debugDetailOverlay)
      World_ResetTickProfile(&game->world);
  }
  if (game->paused) {
    if (game->pauseSettingsOpen)
      Game_SettingsInput(game);
    else if (Input_ActionPressed(INPUT_CANCEL))
      Game_Resume(game);
    else
      Game_PauseMenuInput(game);
    return;
  }

  bool mapEscaped = Minimap_Update(game);
  if (Minimap_IsOpen()) {
    World_Update(&game->world, game->player.camera.position);
    return;
  }
  if (mapEscaped)
    game->skipMouseDelta = true;

  bool statsEscaped = StatsPanel_Update(game);
  if (StatsPanel_IsOpen()) {
    World_Update(&game->world, game->player.camera.position);
    return;
  }
  if (statsEscaped)
    game->skipMouseDelta = true;

  bool cmdEscaped = Commands_Update(game);
  if (Commands_IsOpen()) {
    World_Update(&game->world, game->player.camera.position);
    return;
  }

  Quests_Evaluate(game);

  InputAction consumedAction = INPUT_ACTION_INVALID;
  if (!game->guiSearchActive) {
    unsigned activeCtx =
        game->invOpen ? KEYBIND_CTX_INVENTORY : KEYBIND_CTX_WORLD;
    for (int i = 0; i < keybindCount; i++) {
      if ((keybinds[i].contexts & activeCtx) != 0 &&
          Input_ActionPressed(keybinds[i].action) &&
          keybinds[i].fn(game, keybinds[i].user)) {
        consumedAction = keybinds[i].action;
        break;
      }
    }
  }

  if (Input_ActionPressed(INPUT_INVENTORY) &&
      !(game->invOpen && game->guiSearchActive)) {
    if (game->invOpen && game->recipeView.open) {
      game->recipeView.open = false;
    } else {
      game->invOpen = !game->invOpen;
      if (game->invOpen) {
        Game_EnterGuiMode(game);
        game->guiSearchActive = false;
        game->guiSearchSelectAll = false;
      } else {
        Game_LeaveGuiMode(game);
        game->guiOpen = false;
        game->guiSearchActive = false;
        game->recipeView.open = false;
      }
    }
  }

  if (!game->invOpen && !cmdEscaped && !mapEscaped && !Region_SelectActive() &&
      Input_ActionPressed(INPUT_PAUSE)) {
    game->paused = true;
    EnableCursor();
    GetMouseDelta();
    game->skipMouseDelta = true;
  }
  if (!game->invOpen) {
    Player_UpdateEx(&game->player, &game->world, game->skipMouseDelta);
    game->skipMouseDelta = false;
  }
  World_Update(&game->world, game->player.camera.position);

  Game_UpdateDrops(game, GetFrameTime());

  if (!game->invOpen) {
    for (int i = 0; i < 9; i++)
      if (Input_ActionPressed((InputAction)(INPUT_HOTBAR_1 + i)))
        game->hotbarSlot = i;
  }
  if (!game->invOpen) {
    int wheel = (int)Ui_WheelMove();
    if (wheel != 0) {
      bool ctrlWheel = Input_ModDown(INPUT_MOD_CTRL);
      ItemStack *held = Game_HeldStack(game);
      ItemId next = ctrlWheel
                        ? Colorful_CycleVariant(held->id, wheel > 0 ? 1 : -1)
                        : ITEM_NONE;
      if (next != ITEM_NONE) {
        uint64_t maxs = (uint64_t)ItemStack_Max(next);
        held->id = next;
        if (held->count > maxs)
          held->count = maxs;
        held->fluid = (FluidStack){FLUID_NONE, 0};
        held->durability = Item_Get(next)->durability;
        held->instanceId = 0;
      } else {
        game->hotbarSlot -= wheel;
        if (game->hotbarSlot < 0)
          game->hotbarSlot = 8;
        if (game->hotbarSlot > 8)
          game->hotbarSlot = 0;
      }
    }
  }

  if (!game->invOpen && Input_ActionPressed(INPUT_DROP)) {
    ItemStack *sel = Game_HeldStack(game);
    if (sel->count > 0) {

      Vector3 fwd = Vector3Normalize(Vector3Subtract(
          game->player.camera.target, game->player.camera.position));
      Vector3 flat = (Vector3){fwd.x, 0.0f, fwd.z};
      float flen = Vector3Length(flat);
      flat = flen > 0.001f ? Vector3Scale(flat, 1.0f / flen)
                           : (Vector3){0.0f, 0.0f, 1.0f};
      Vector3 pos = Vector3Add(game->player.camera.position,
                               (Vector3){flat.x * 0.9f, -0.2f, flat.z * 0.9f});
      Vector3 vel = (Vector3){flat.x * 2.5f, 3.0f, flat.z * 2.5f};
      DroppedItem *d = GameAllocDrop(game);
      d->pos = pos;
      d->vel = vel;
      d->id = sel->id;
      d->count = 1;
      d->fluid = sel->count == 1 ? sel->fluid : (FluidStack){0};
      d->durability = sel->durability;
      d->instanceId = sel->instanceId;
      d->rot = 0;
      d->pickupDelay = 1.5f;
      d->active = true;
      sel->count--;
      if (sel->count == 0)
        ItemStack_Clear(sel);
    }
  }

  UiInventory_Update(game);
  if (game->guiOpen && !game->gui.detached) {
    BlockId gb = (BlockId)World_GetBlock(&game->world, game->guiBlockX,
                                         game->guiBlockY, game->guiBlockZ);
    BlockType *gbt = Block_GetType(gb);
    if (gb == BLOCK_AIR || gbt == NULL || gbt->onInteract == NULL) {
      game->guiOpen = false;
      GuiScreen_Clear(&game->gui);
    }
  }

  {
    float now = GetTime();
    if (now - lastSaveTime > 30.0f) {
      Game_Autosave(game);
    }
  }

  Vector3 origin = game->player.camera.position;
  Vector3 target = game->player.camera.target;
  Vector3 dir = Vector3Normalize(Vector3Subtract(target, origin));

  game->hasTarget = World_Raycast(&game->world, origin, dir, &game->targetBlock,
                                  &game->targetNormal) != 0;
  int bx = (int)game->targetBlock.x;
  int by = (int)game->targetBlock.y;
  int bz = (int)game->targetBlock.z;

  if (Region_SelectActive()) {
    Region_SelectUpdate(game);
    return;
  }

  if (game->placeCooldown > 0.0f)
    game->placeCooldown -= GetFrameTime();
  bool ctrlHeld = Input_ModDown(INPUT_MOD_CTRL);
  bool altHeld = Input_ModDown(INPUT_MOD_ALT);
  BlockId aimId = (BlockId)World_GetBlock(&game->world, bx, by, bz);
  if (!game->invOpen && !game->guiOpen && game->hasTarget && !ctrlHeld &&
      !altHeld && !Input_ModDown(INPUT_MOD_SHIFT) &&
      consumedAction != INPUT_PULL_NEARBY &&
      Input_ActionPressed(INPUT_PULL_NEARBY)) {
    ItemId aimItem = Item_ForBlock(aimId);
    if (aimItem != ITEM_NONE)
      PullItemFromNearbyToHotbar(game, aimItem);
  }
  bool placeWant =
      !game->invOpen && !altHeld &&
      (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) ||
       (IsMouseButtonDown(MOUSE_BUTTON_RIGHT) && game->placeCooldown <= 0.0f));
  if (placeWant) {
    ItemStack *useSel = Game_HeldStack(game);
    bool used = Item_Use(Item_Get(useSel->id), useSel, game, ITEM_USE_RIGHT,
                         IsMouseButtonDown(MOUSE_BUTTON_RIGHT) &&
                             !IsMouseButtonPressed(MOUSE_BUTTON_RIGHT));
    if (game->hasTarget) {
      int px = bx + (int)game->targetNormal.x;
      int py = by + (int)game->targetNormal.y;
      int pz = bz + (int)game->targetNormal.z;

      bool crouching = game->player.crouching;
      bool shiftHeld = crouching || Input_ModDown(INPUT_MOD_SHIFT) ||
                       Input_ModDown(INPUT_MOD_CTRL);
      if (!used && shiftHeld && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        BlockId tbid = (BlockId)World_GetBlock(&game->world, bx, by, bz);
        BlockType *tbt = Block_GetType(tbid);
        if (tbt != NULL && tbt->onCrouchInteract != NULL) {
          BlockDir hitFace = game->targetNormal.x > 0.5f    ? BLOCK_DIR_POS_X
                             : game->targetNormal.x < -0.5f ? BLOCK_DIR_NEG_X
                             : game->targetNormal.y > 0.5f  ? BLOCK_DIR_POS_Y
                             : game->targetNormal.y < -0.5f ? BLOCK_DIR_NEG_Y
                             : game->targetNormal.z > 0.5f  ? BLOCK_DIR_POS_Z
                                                            : BLOCK_DIR_NEG_Z;
          BlockDir picked = Block_PickArmDir(tbid, bx, by, bz, origin, dir);
          BlockDir useFace = (int)picked >= 0 ? picked : hitFace;
          if (tbt->onCrouchInteract(&game->world, bx, by, bz, useFace, game)) {
            game->placeCooldown = 0.45f;
            return;
          }
        }
      }
      if (!used && !crouching && IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) &&
          Game_HoldingTag(game, "tool:wrench")) {
        BlockId wrenchTarget =
            (BlockId)World_GetBlock(&game->world, bx, by, bz);
        const MachineDef *wrenchMachine = Block_GetMachineDef(wrenchTarget);
        if (wrenchMachine != NULL && wrenchMachine->multiblock == NULL) {
          BlockDir clickSide =
              FaceClickSide(game->targetBlock, game->targetNormal, origin, dir);
          if ((int)clickSide >= 0)
            Machine_CycleSideIo(&game->world, bx, by, bz, clickSide);
          game->placeCooldown = 0.25f;
          return;
        }
      }
      if (!used && !crouching &&
          Block_Interact(&game->world, bx, by, bz, game)) {
        game->placeCooldown = 0.45f;
        return;
      }

      ItemStack *sel = Game_HeldStack(game);
      Item *it = Item_Get(sel->id);
      if (!used && sel->count > 0 && it->type == ITEM_TYPE_BLOCK &&
          it->blockId != 0 && World_GetBlock(&game->world, px, py, pz) == 0 &&
          !Player_BlockCollidesWithPlayer(&game->player, px, py, pz)) {
        World_SetBlock(&game->world, px, py, pz, it->blockId);

        Vector3 fwd = Vector3Subtract(game->player.camera.target,
                                      game->player.camera.position);
        fwd.y = 0.0f;
        World_SetBlockFacing(&game->world, px, py, pz,
                             (int)BlockFacing_FromForward(fwd));
        sel->count--;
        if (sel->count == 0)
          sel->id = 0;
        game->placeCooldown = 0.25f;
      } else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        game->placeCooldown = 0.0f;
      }
    } else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
      game->placeCooldown = 0.0f;
    }
  }

  bool leftUsed = false;
  if (!game->invOpen && !ctrlHeld && !altHeld &&
      IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
    ItemStack *useSel = Game_HeldStack(game);
    leftUsed =
        Item_Use(Item_Get(useSel->id), useSel, game, ITEM_USE_LEFT, true);
  }

  if (!game->hasTarget)
    return;

  if (!leftUsed && !game->invOpen && !ctrlHeld && !altHeld &&
      IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
    BlockId target = (BlockId)World_GetBlock(&game->world, bx, by, bz);
    BlockType *bt = Block_GetType(target);
    bool sameCoords =
        game->breakX == bx && game->breakY == by && game->breakZ == bz;

    if (target == BLOCK_AIR) {
      game->breakProgress = 0.0f;
    } else if (!sameCoords) {
      game->breakX = bx;
      game->breakY = by;
      game->breakZ = bz;
      game->breakProgress = 0.0f;
    } else {
      ItemStack *held = Game_HeldStack(game);
      Item *heldItem = Item_Get(held->id);
      float multi = heldItem->hardnessMulti;
      if (multi <= 0.0f)
        multi = 1.0f;
      float need = bt->hardness;
      if (!World_TechUnlocked(&game->world, bt->minTier)) {
        game->breakProgress = 0.0f;
      } else {
        game->breakProgress += GetFrameTime() * multi;
        if (game->breakProgress >= need) {
          if (Game_BreakBlockAt(game, bx, by, bz, held, false)) {
            int radius = heldItem->breakRadius;
            if (radius > 0) {
              Vector3 nrm = game->targetNormal;
              int ux = 0, uy = 0, uz = 0, vx = 0, vy = 0, vz = 0;
              if (fabsf(nrm.x) > 0.5f) {
                uy = 1;
                vz = 1;
              } else if (fabsf(nrm.y) > 0.5f) {
                ux = 1;
                vz = 1;
              } else {
                ux = 1;
                vy = 1;
              }
              for (int a = -radius; a <= radius && held->count > 0; a++) {
                for (int b = -radius; b <= radius && held->count > 0; b++) {
                  if (a == 0 && b == 0)
                    continue;
                  Game_BreakBlockAt(game, bx + a * ux + b * vx,
                                    by + a * uy + b * vy, bz + a * uz + b * vz,
                                    held, true);
                }
              }
            }
          }
          game->breakProgress = 0.0f;
          game->breakX = game->breakY = game->breakZ = INT_MIN;
        }
      }
    }
  } else {
    game->breakProgress = 0.0f;
  }

  if (!game->invOpen && IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE)) {
    BlockId target = (BlockId)World_GetBlock(&game->world, bx, by, bz);
    ItemId blockItem = Item_ForBlock(target);
    ItemStack *found = blockItem != ITEM_NONE
                           ? Game_FindInventoryStack(game, blockItem)
                           : NULL;
    ItemStack *sel = Game_HeldStack(game);
    if (found != NULL && found != sel) {
      ItemStack tmp = *sel;
      *sel = *found;
      *found = tmp;
    }
  }

  if (!game->invOpen && !game->guiOpen && ctrlHeld &&
      IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
    if (!sweepActive) {
      sweepActive = true;
      sweepCount = 0;
    }
    BlockId target = (BlockId)World_GetBlock(&game->world, bx, by, bz);
    BlockType *bt = Block_GetType(target);
    ItemCapability cap = {0};
    bool capLoot =
        bt != NULL && bt->machineIndex < 0 &&
        World_BlockMaybeHasCapability(&game->world, bx, by, bz, CAP_ITEM) &&
        World_GetItemCapability(&game->world, bx, by, bz, &cap);
    if (bt != NULL && (bt->machineIndex >= 0 || capLoot)) {
      SweepFadeAdd(bx, by, bz, 0);
      bool seen = false;
      for (int i = 0; i < sweepCount; i++) {
        if (sweepCoords[i][0] == bx && sweepCoords[i][1] == by &&
            sweepCoords[i][2] == bz) {
          seen = true;
          break;
        }
      }
      if (!seen) {
        if (sweepCount < 512) {
          sweepCoords[sweepCount][0] = bx;
          sweepCoords[sweepCount][1] = by;
          sweepCoords[sweepCount][2] = bz;
          sweepCount++;
        }
        if (bt->machineIndex >= 0) {
          Game_LootMachineOutputs(game, bx, by, bz, false);
        } else {
          for (int i = 0; i < ItemCap_SlotCount(&cap); i++) {
            ItemStack stack = {0};
            if (!ItemCap_Get(&cap, i, &stack) || stack.count == 0)
              continue;
            ItemStack before = stack;
            Game_AddStackToInventory(game, &stack);
            if (stack.count != before.count)
              ItemCap_Set(&cap, i, stack);
          }
        }
      }
    }
  } else {
    sweepActive = false;
    sweepCount = 0;
  }

  bool insertHeld = altHeld;
  if (!game->invOpen && !game->guiOpen && insertHeld &&
      IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
    if (!insertSweepActive) {
      insertSweepActive = true;
      insertSweepCount = 0;
    }
    BlockId target = (BlockId)World_GetBlock(&game->world, bx, by, bz);
    BlockType *bt = Block_GetType(target);
    if (bt != NULL && bt->machineIndex >= 0) {
      const MachineDef *def = Machine_Get(bt->machineIndex);
      ItemStack *sel = Game_HeldStack(game);
      bool accepts = false;
      if (def != NULL && sel->count > 0 && sel->id != ITEM_NONE) {
        for (int si = 0; si < def->slotCount && !accepts; si++)
          accepts = Machine_SlotAccept(def, si, sel->id, sel->count);
      }
      bool seen = false;
      for (int i = 0; i < insertSweepCount; i++) {
        if (insertSweepCoords[i][0] == bx && insertSweepCoords[i][1] == by &&
            insertSweepCoords[i][2] == bz) {
          seen = true;
          break;
        }
      }
      if (accepts && !seen) {
        if (insertSweepCount < 512) {
          insertSweepCoords[insertSweepCount][0] = bx;
          insertSweepCoords[insertSweepCount][1] = by;
          insertSweepCoords[insertSweepCount][2] = bz;
          insertSweepCount++;
        }
      }
    }
  } else {
    if (insertSweepActive)
      Game_DistributeHotbarStack(game);
    insertSweepActive = false;
    insertSweepCount = 0;
  }

  if (!game->invOpen && !game->guiOpen && altHeld &&
      IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
    if (!drainSweepActive) {
      drainSweepActive = true;
      drainSweepCount = 0;
    }
    BlockId target = (BlockId)World_GetBlock(&game->world, bx, by, bz);
    BlockType *bt = Block_GetType(target);
    if (bt != NULL && bt->machineIndex >= 0) {
      SweepFadeAdd(bx, by, bz, 1);
      bool seen = false;
      for (int i = 0; i < drainSweepCount; i++) {
        if (drainSweepCoords[i][0] == bx && drainSweepCoords[i][1] == by &&
            drainSweepCoords[i][2] == bz) {
          seen = true;
          break;
        }
      }
      if (!seen) {
        if (drainSweepCount < 512) {
          drainSweepCoords[drainSweepCount][0] = bx;
          drainSweepCoords[drainSweepCount][1] = by;
          drainSweepCoords[drainSweepCount][2] = bz;
          drainSweepCount++;
        }
        Game_LootMachineOutputs(game, bx, by, bz, true);
      }
    }
  } else {
    drainSweepActive = false;
    drainSweepCount = 0;
  }
}

void Game_DrawCursor(GameState *game) {
  float cx = game->w / 2.0f;
  float cy = game->h / 2.0f;

  float size = 10.0f;
  float thickness = 2.0f;

  DrawRectangle((int)(cx - size), (int)(cy - thickness / 2), (int)(size * 2),
                (int)thickness, WHITE);
  DrawRectangle((int)(cx - thickness / 2), (int)(cy - size), (int)thickness,
                (int)(size * 2), WHITE);
}

static void DrawThickBoxWires(Vector3 mn, Vector3 mx, float t, Color col) {
  Vector3 c = {(mn.x + mx.x) * 0.5f, (mn.y + mx.y) * 0.5f,
               (mn.z + mx.z) * 0.5f};
  float ex = mx.x - mn.x + t, ey = mx.y - mn.y + t, ez = mx.z - mn.z + t;
  DrawCube((Vector3){c.x, mn.y, mn.z}, ex, t, t, col);
  DrawCube((Vector3){c.x, mn.y, mx.z}, ex, t, t, col);
  DrawCube((Vector3){c.x, mx.y, mn.z}, ex, t, t, col);
  DrawCube((Vector3){c.x, mx.y, mx.z}, ex, t, t, col);
  DrawCube((Vector3){mn.x, c.y, mn.z}, t, ey, t, col);
  DrawCube((Vector3){mx.x, c.y, mn.z}, t, ey, t, col);
  DrawCube((Vector3){mn.x, c.y, mx.z}, t, ey, t, col);
  DrawCube((Vector3){mx.x, c.y, mx.z}, t, ey, t, col);
  DrawCube((Vector3){mn.x, mn.y, c.z}, t, t, ez, col);
  DrawCube((Vector3){mx.x, mn.y, c.z}, t, t, ez, col);
  DrawCube((Vector3){mn.x, mx.y, c.z}, t, t, ez, col);
  DrawCube((Vector3){mx.x, mx.y, c.z}, t, t, ez, col);
}

static void DrawBlockThickWires(World *world, int x, int y, int z, float t,
                                Color col) {
  BlockBox boxes[7];
  int n = World_BlockBoxes(world, x, y, z, boxes, 7);
  if (n == 0) {
    DrawThickBoxWires(
        (Vector3){(float)x - 0.01f, (float)y - 0.01f, (float)z - 0.01f},
        (Vector3){(float)x + 1.01f, (float)y + 1.01f, (float)z + 1.01f}, t,
        col);
    return;
  }
  for (int i = 0; i < n; i++)
    DrawThickBoxWires(boxes[i].min, boxes[i].max, t, col);
}

static void DrawSweepHighlights(World *world) {
  if (insertSweepActive) {
    for (int i = 0; i < insertSweepCount; i++)
      DrawBlockThickWires(world, insertSweepCoords[i][0],
                          insertSweepCoords[i][1], insertSweepCoords[i][2],
                          0.05f, (Color){60, 140, 255, 220});
  }
  double now = GetTime();
  for (int i = 0; i < sweepFadeCount; i++) {
    double e = now - sweepFadeStart[i];
    if (e >= SWEEP_FADE_HOLD + SWEEP_FADE_TIME)
      continue;
    float a = e < SWEEP_FADE_HOLD
                  ? 1.0f
                  : 1.0f - (float)((e - SWEEP_FADE_HOLD) / SWEEP_FADE_TIME);
    Color c = sweepFadeKind[i] == 1 ? (Color){170, 70, 0, 255}
                                    : (Color){255, 140, 0, 255};
    c.a = (unsigned char)(220.0f * a);
    DrawBlockThickWires(world, sweepFadeCoords[i][0], sweepFadeCoords[i][1],
                        sweepFadeCoords[i][2], 0.05f, c);
  }
}

static Vector3 FacePoint(Vector3 origin, Vector3 u, Vector3 v, float fu,
                         float fv) {
  return (Vector3){origin.x + u.x * fu + v.x * fv,
                   origin.y + u.y * fu + v.y * fv,
                   origin.z + u.z * fu + v.z * fv};
}

static BlockDir DirFromVector(Vector3 d) {
  if (fabsf(d.x) > 0.5f)
    return d.x > 0.0f ? BLOCK_DIR_POS_X : BLOCK_DIR_NEG_X;
  if (fabsf(d.y) > 0.5f)
    return d.y > 0.0f ? BLOCK_DIR_POS_Y : BLOCK_DIR_NEG_Y;
  return d.z > 0.0f ? BLOCK_DIR_POS_Z : BLOCK_DIR_NEG_Z;
}

static Color SideIoColor(int mode) {
  if (mode == 1)
    return (Color){80, 140, 255, 255};
  if (mode == 2)
    return (Color){255, 140, 40, 255};
  return WHITE;
}

static void DrawFaceLine(Vector3 a, Vector3 b, Vector3 normal, float half,
                         Color color) {
  Vector3 d = Vector3Subtract(b, a);
  if (Vector3LengthSqr(d) < 1e-9f)
    return;
  Vector3 perp = Vector3CrossProduct(normal, Vector3Normalize(d));
  perp = Vector3Scale(Vector3Normalize(perp), half);
  Vector3 a0 = Vector3Add(a, perp);
  Vector3 a1 = Vector3Subtract(a, perp);
  Vector3 b0 = Vector3Add(b, perp);
  Vector3 b1 = Vector3Subtract(b, perp);
  DrawTriangle3D(a0, a1, b0, color);
  DrawTriangle3D(a1, b1, b0, color);
}

static void DrawMachineFaceSplit(World *world, Vector3 block, Vector3 normal) {
  Vector3 origin = block;
  Vector3 u = {1, 0, 0};
  Vector3 v = {0, 1, 0};
  if (normal.x > 0.5f) {
    origin.x += 1.0f;
    u = (Vector3){0, 1, 0};
    v = (Vector3){0, 0, 1};
  } else if (normal.x < -0.5f) {
    u = (Vector3){0, 1, 0};
    v = (Vector3){0, 0, 1};
  } else if (normal.y > 0.5f) {
    origin.y += 1.0f;
    v = (Vector3){0, 0, 1};
  } else if (normal.y < -0.5f) {
    v = (Vector3){0, 0, 1};
  } else if (normal.z > 0.5f) {
    origin.z += 1.0f;
  }
  origin.x += normal.x * 0.012f;
  origin.y += normal.y * 0.012f;
  origin.z += normal.z * 0.012f;

  const float lo = 1.0f / 6.0f;
  const float hi = 5.0f / 6.0f;
  Vector3 out[4] = {
      FacePoint(origin, u, v, 0, 0), FacePoint(origin, u, v, 1, 0),
      FacePoint(origin, u, v, 1, 1), FacePoint(origin, u, v, 0, 1)};
  Vector3 in[4] = {
      FacePoint(origin, u, v, lo, lo), FacePoint(origin, u, v, hi, lo),
      FacePoint(origin, u, v, hi, hi), FacePoint(origin, u, v, lo, hi)};
  Vector3 edgeDir[4] = {Vector3Negate(v), u, v, Vector3Negate(u)};
  const float half = 0.006f;
  for (int i = 0; i < 4; i++) {
    BlockDir side = DirFromVector(edgeDir[i]);
    int mode = Machine_SideIoMode(world, (int)block.x, (int)block.y,
                                  (int)block.z, side);
    DrawFaceLine(out[i], out[(i + 1) % 4], normal, half, SideIoColor(mode));
    DrawFaceLine(in[i], in[(i + 1) % 4], normal, half, WHITE);
    DrawFaceLine(out[i], in[i], normal, half, WHITE);
  }
}

void Game_Draw3D(GameState *game) {
  ClearBackground((Color){145, 160, 175, 255});

  float fogEnd = (float)(game->world.render_distance * CHUNK_SIZE);
  float fogStart = fogEnd - (float)CHUNK_SIZE;
  Vector3 camPos = game->player.camera.position;
  Game_EnsureFogShader();
  SetShaderValue(fogShader, fogLocViewPos, &camPos, SHADER_UNIFORM_VEC3);
  SetShaderValue(fogShader, fogLocFogStart, &fogStart, SHADER_UNIFORM_FLOAT);
  SetShaderValue(fogShader, fogLocFogEnd, &fogEnd, SHADER_UNIFORM_FLOAT);

  World_Draw(&game->world, game->player.camera, fogShader);
  Hologram_Draw(game);
  DrawSweepHighlights(&game->world);
  Region_SelectDraw();

  if (game->hasTarget) {
    bool faceSplit = false;
    if (Game_HoldingTag(game, "tool:wrench")) {
      BlockId targetId = (BlockId)World_GetBlock(
          &game->world, (int)game->targetBlock.x, (int)game->targetBlock.y,
          (int)game->targetBlock.z);
      const MachineDef *targetMachine = Block_GetMachineDef(targetId);
      if (targetMachine != NULL && targetMachine->multiblock == NULL) {
        DrawMachineFaceSplit(&game->world, game->targetBlock,
                             game->targetNormal);
        faceSplit = true;
      }
    }
    if (!faceSplit) {
      BlockBox boxes[7];
      int boxCount = World_BlockBoxes(&game->world, (int)game->targetBlock.x,
                                      (int)game->targetBlock.y,
                                      (int)game->targetBlock.z, boxes, 7);
      if (boxCount == 0) {
        Vector3 center =
            Vector3Add(game->targetBlock, (Vector3){0.5f, 0.5f, 0.5f});
        DrawCubeWires(center, 1.01f, 1.01f, 1.01f, WHITE);
      }
      for (int bi = 0; bi < boxCount; bi++) {
        Vector3 center = {(boxes[bi].min.x + boxes[bi].max.x) * 0.5f,
                          (boxes[bi].min.y + boxes[bi].max.y) * 0.5f,
                          (boxes[bi].min.z + boxes[bi].max.z) * 0.5f};
        DrawCubeWires(center, boxes[bi].max.x - boxes[bi].min.x + 0.01f,
                      boxes[bi].max.y - boxes[bi].min.y + 0.01f,
                      boxes[bi].max.z - boxes[bi].min.z + 0.01f, WHITE);
      }
    }
    {
      ItemStack *held = Game_HeldStack(game);
      Item *heldItem =
          (held != NULL && held->count > 0) ? Item_Get(held->id) : NULL;
      int radius = heldItem != NULL ? heldItem->breakRadius : 0;
      int bx = (int)game->targetBlock.x, by = (int)game->targetBlock.y,
          bz = (int)game->targetBlock.z;
      bool breakingThis = game->breakProgress > 0.0f && bx == game->breakX &&
                          by == game->breakY && bz == game->breakZ;
      if (radius > 0 && !breakingThis) {
        Vector3 nrm = game->targetNormal;
        int ux = 0, uy = 0, uz = 0, vx = 0, vy = 0, vz = 0;
        if (fabsf(nrm.x) > 0.5f) {
          uy = 1;
          vz = 1;
        } else if (fabsf(nrm.y) > 0.5f) {
          ux = 1;
          vz = 1;
        } else {
          ux = 1;
          vy = 1;
        }
        for (int oa = -radius; oa <= radius; oa++) {
          for (int ob = -radius; ob <= radius; ob++) {
            if (oa == 0 && ob == 0)
              continue;
            int cx2 = bx + oa * ux + ob * vx;
            int cy2 = by + oa * uy + ob * vy;
            int cz2 = bz + oa * uz + ob * vz;
            BlockId nid = (BlockId)World_GetBlock(&game->world, cx2, cy2, cz2);
            if (nid == BLOCK_AIR)
              continue;
            BlockType *nt = Block_GetType(nid);
            if (nt == NULL || nt->hardness <= 0.0f || nt->machine != NULL ||
                nt->machineIndex >= 0 ||
                !World_TechUnlocked(&game->world, nt->minTier))
              continue;
            DrawCubeWires((Vector3){(float)cx2 + 0.5f, (float)cy2 + 0.5f,
                                    (float)cz2 + 0.5f},
                          1.02f, 1.02f, 1.02f, WHITE);
          }
        }
      }
    }
    if (game->breakProgress > 0.0f) {
      int bx = (int)game->targetBlock.x, by = (int)game->targetBlock.y,
          bz = (int)game->targetBlock.z;
      if (bx == game->breakX && by == game->breakY && bz == game->breakZ) {
        BlockType *bt =
            Block_GetType((BlockId)World_GetBlock(&game->world, bx, by, bz));
        float need = bt->hardness > 0.0f ? bt->hardness : 1.0f;
        float t = game->breakProgress / need;
        if (t > 1.0f)
          t = 1.0f;
        unsigned char a = (unsigned char)(t * 140.0f);
        ItemStack *held = Game_HeldStack(game);
        Item *heldItem = Item_Get(held->id);
        int radius = heldItem != NULL ? heldItem->breakRadius : 0;
        Vector3 nrm = game->targetNormal;
        int ux = 0, uy = 0, uz = 0, vx = 0, vy = 0, vz = 0;
        if (fabsf(nrm.x) > 0.5f) {
          uy = 1;
          vz = 1;
        } else if (fabsf(nrm.y) > 0.5f) {
          ux = 1;
          vz = 1;
        } else {
          ux = 1;
          vy = 1;
        }
        for (int oa = -radius; oa <= radius; oa++) {
          for (int ob = -radius; ob <= radius; ob++) {
            int cx2 = bx + oa * ux + ob * vx;
            int cy2 = by + oa * uy + ob * vy;
            int cz2 = bz + oa * uz + ob * vz;
            if (oa != 0 || ob != 0) {
              BlockId nid =
                  (BlockId)World_GetBlock(&game->world, cx2, cy2, cz2);
              if (nid == BLOCK_AIR)
                continue;
              BlockType *nt = Block_GetType(nid);
              if (nt == NULL || nt->hardness <= 0.0f || nt->machine != NULL ||
                  nt->machineIndex >= 0 ||
                  !World_TechUnlocked(&game->world, nt->minTier))
                continue;
            }
            Vector3 c2 = {(float)cx2 + 0.5f, (float)cy2 + 0.5f,
                          (float)cz2 + 0.5f};
            DrawCube(c2, 1.02f, 1.02f, 1.02f, (Color){0, 0, 0, a});
            float s = 1.02f + t * 0.04f;
            DrawCubeWires(
                c2, s, s, s,
                (Color){255, 255, 255, (unsigned char)(80 + t * 120)});
          }
        }
      }
    }
  }

  for (int i = 0; i < arrlen(game->drops); i++) {
    if (!game->drops[i].active)
      continue;
    ItemStack dropStack = {game->drops[i].id, game->drops[i].count,
                           game->drops[i].fluid};
    DrawItemWorld(&dropStack, game->player.camera, game->drops[i].pos,
                  game->drops[i].rot);
  }
}

void Game_DrawHotbar(GameState *game) {
  const int slotSize = GUI_SLOT_SIZE;
  const int padding = 8;
  const int count = 9;

  int total = count * slotSize + (count - 1) * padding;
  int startX = (game->w - total) / 2;
  int y = game->h - slotSize - 24;

  for (int i = 0; i < count; i++) {
    int x = startX + i * (slotSize + padding);
    bool selected = (i == game->hotbarSlot);
    Color tint = Ui_Tint(selected);
    Ui_DrawPanel(
        UI_PANEL_SLOT,
        (Rectangle){(float)x, (float)y, (float)slotSize, (float)slotSize},
        tint);
    if (selected)
      DrawRectangleLines(x, y, slotSize, slotSize, WHITE);

    ItemStack *st = &game->mainInv[MAIN_INV_SLOTS + i];
    if (st->count > 0) {
      DrawStackIcon(st, (float)x + 4, (float)y + 4, (float)(slotSize - 8),
                    true);
      char countText[48];
      U128_Format(countText, sizeof(countText), st->count);
      float tw = MeasureTextEx(Ui_Font(), countText, Ui_Scale(20), 0).x;
      DrawTextEx(
          Ui_Font(), countText,
          (Vector2){(float)(x + slotSize - 4) - tw, (float)(y + slotSize - 20)},
          Ui_Scale(20), 0, WHITE);
    }
  }

  ItemStack *sel = Game_HeldStack(game);
  if (sel->count > 0)
    DrawTextEx(Ui_Font(), Item_Get(sel->id)->name,
               (Vector2){(float)(startX), (float)(y - 18)}, Ui_Scale(16), 0,
               WHITE);
}

void Game_DrawInventory(GameState *game) { UiInventory_Draw(game); }

static void DrawTargetInfo(GameState *game) {
  if (!game->hasTarget)
    return;
  int bx = (int)game->targetBlock.x, by = (int)game->targetBlock.y,
      bz = (int)game->targetBlock.z;
  BlockId bid = (BlockId)World_GetBlock(&game->world, bx, by, bz);
  if (bid == BLOCK_AIR)
    return;
  BlockType *bt = Block_GetType(bid);
  const char *name = (bt && bt->name) ? bt->name : "Unknown";

  char lines[16][128];
  int lineCount = 0;
  snprintf(lines[lineCount++], sizeof(lines[0]), "%s", name);
  if (bt != NULL && !World_TechUnlocked(&game->world, bt->minTier) &&
      lineCount < 16) {
    const char *tn = VoltageTier_Name((VoltageTier)bt->minTier);
    snprintf(lines[lineCount++], sizeof(lines[0]), "Locked: requires %s",
             tn != NULL ? tn : "higher technology");
  }
  const MachineDef *mbDef = Block_GetMachineDef(bid);
  BlockState *st = World_GetBlockState(&game->world, bx, by, bz);
  unsigned recipeTime = 0;
  if (mbDef != NULL && mbDef->multiblock != NULL && st != NULL) {
    bool formed = Multiblock_IsFormed(&game->world, bx, by, bz);
    if (lineCount < 16)
      snprintf(lines[lineCount++], sizeof(lines[0]), "Multiblock: %s",
               formed ? "formed" : "not formed");
    if (!formed && lineCount < 16) {
      char reason[96];
      if (Multiblock_ExplainIncomplete(&game->world, bx, by, bz,
                                       mbDef->multiblock, reason,
                                       sizeof(reason)))
        snprintf(lines[lineCount++], sizeof(lines[0]), "Why: %s", reason);
    }
    int inCap = mbDef->slotCount > 0 ? mbDef->slotCount : 1;
    ItemStack inBuf[inCap];
    int inN = 0;
    int fluidCap = mbDef->fluidTankCount > 0 ? mbDef->fluidTankCount : 1;
    FluidStack fluidBuf[fluidCap];
    int fluidN = 0;
    for (int i = 0; i < mbDef->slotCount && i < st->slotCount && inN < inCap;
         i++)
      if (mbDef->slots[i].role == MACHINE_SLOT_INPUT)
        inBuf[inN++] = st->slots[i];
    for (int i = 0;
         i < mbDef->fluidTankCount && i < st->fluidCount && fluidN < fluidCap;
         i++)
      if (mbDef->fluidTanks[i].input)
        fluidBuf[fluidN++] =
            (FluidStack){st->fluids[i].id, st->fluids[i].amount};
    const Recipe *r = NULL;
    for (int ri = 0; ri < Machine_RecipeIdCount(mbDef) && r == NULL; ri++) {
      const char *recipeMachine = Machine_RecipeIdAt(mbDef, ri);
      if ((recipeMachine == NULL || recipeMachine[0] == '\0') && ri == 0)
        recipeMachine = mbDef->id;
      if (recipeMachine == NULL || recipeMachine[0] == '\0')
        continue;
      r = Recipes_MatchExtended(recipeMachine, inBuf, inN, fluidBuf, fluidN);
    }
    if (r != NULL)
      recipeTime = r->time != 0 ? r->time : TICK_HZ;
  }
  if (st != NULL && lineCount < 16) {
    int status = BlockState_GetInt(st, MACHINE_STATUS_KEY, 0);
    const char *statusName = Machine_StatusName(status);
    const char *statusColor = Machine_StatusColor(status);
    if (statusName != NULL && statusColor != NULL)
      snprintf(lines[lineCount++], sizeof(lines[0]), "Status: ^%s%s",
               statusColor, statusName);
  }
  if (st) {
    int slotMax = mbDef != NULL ? mbDef->slotCount : st->slotCount;
    int energyMax = mbDef != NULL ? mbDef->energyStorageCount
                                  : (bt != NULL ? bt->energyPortCount : 0);
    int fluidMax = mbDef != NULL
                       ? mbDef->fluidTankCount
                       : (bt != NULL ? bt->fluidPortCount : st->fluidCount);
    for (int i = 0; i < st->slotCount && i < slotMax && lineCount < 16; i++) {
      if (st->slots[i].id == 0 || st->slots[i].count == 0)
        continue;
      if (Item_HasTag(st->slots[i].id, "providence_core"))
        continue;
      Item *it = Item_Get(st->slots[i].id);
      char countText[48];
      U128_Format(countText, sizeof(countText), st->slots[i].count);
      snprintf(lines[lineCount++], sizeof(lines[0]), "%s x%s",
               (it && it->name) ? it->name : "item", countText);
    }
    for (int i = 0; i < st->energyCount && i < energyMax && lineCount < 16;
         i++) {
      U128 a = st->energy[i].amount, c = st->energy[i].capacity;
      if (c == 0 && a == 0)
        continue;
      char aText[48], cText[48];
      U128_Format(aText, sizeof(aText), a);
      U128_Format(cText, sizeof(cText), c);
      snprintf(lines[lineCount++], sizeof(lines[0]), "EU: %s/%s", aText, cText);
    }
    for (int i = 0; i < st->fluidCount && i < fluidMax && lineCount < 16; i++) {
      FluidStack fs = {st->fluids[i].id, st->fluids[i].amount};
      U128 cap = st->fluids[i].capacity;
      if (fs.amount == 0)
        continue;
      Fluid *fl = Fluid_Get(fs.id);
      const char *fn =
          (fl && fl->name) ? fl->name : (fs.id == 0 ? "Empty" : "fluid");
      char abuf[48], cbuf[48];
      U128_Format(abuf, sizeof(abuf), fs.amount);
      U128_Format(cbuf, sizeof(cbuf), cap);
      snprintf(lines[lineCount++], sizeof(lines[0]), "%s: %s/%s", fn, abuf,
               cbuf);
    }
    if (recipeTime > 0 && lineCount < 16) {
      int pct = (int)((long long)st->progress * 100 / recipeTime);
      if (pct > 100)
        pct = 100;
      snprintf(lines[lineCount++], sizeof(lines[0]), "Progress: %d%%", pct);
    } else if (st->progress > 0 && lineCount < 16)
      snprintf(lines[lineCount++], sizeof(lines[0]), "Progress: %d",
               st->progress);
    if (mbDef != NULL && lineCount < 16) {
      MachineContext provCtx = {0};
      provCtx.world = &game->world;
      provCtx.x = bx;
      provCtx.y = by;
      provCtx.z = bz;
      provCtx.state = st;
      provCtx.def = mbDef;
      uint8_t provGrade = Machine_Providence(&provCtx);
      if (provGrade > 0) {
        const char *cols[8];
        int colCount = Providence_ColorList((int)provGrade, cols, 8);
        char label[32];
        snprintf(label, sizeof(label), "Providence (%d)", (int)provGrade);
        int labelLen = (int)strlen(label);
        int chunk = colCount > 0 ? (labelLen + colCount - 1) / colCount : 0;
        char *dst = lines[lineCount];
        size_t cap = sizeof(lines[0]);
        size_t oi = 0;
        for (int ci = 0; ci < labelLen && oi + 8 < cap; ci++) {
          if (colCount > 0 && chunk > 0 && ci % chunk == 0) {
            int n = snprintf(dst + oi, cap - oi, "^%s",
                             cols[(ci / chunk) % colCount]);
            if (n > 0)
              oi += (size_t)n;
          }
          if (oi + 1 < cap)
            dst[oi++] = label[ci];
        }
        if (oi + 2 < cap) {
          dst[oi++] = '^';
          dst[oi++] = 'r';
        }
        dst[oi] = '\0';
        lineCount++;
      }
    }
  }

  float iconSize = 40.0f;
  float pad = 10.0f;
  float textXOff = pad + iconSize + 8.0f;
  float w = 220.0f;
  for (int i = 0; i < lineCount; i++) {
    float tw = Ui_MeasureTextMarkup(lines[i], Ui_Scale(20));
    float need = textXOff + tw + pad;
    if (need > w)
      w = need;
  }
  float lineH0 = 24.0f, lineH = 18.0f;
  float h = pad + lineH0 + (lineCount > 1 ? (lineCount - 1) * lineH : 0) + pad;
  if (h < pad + iconSize + pad)
    h = pad + iconSize + pad;
  int x = game->w / 2 - (int)(w / 2);
  int y = 18;
  Ui_DrawPanel(UI_PANEL_TARGET_INFO, (Rectangle){(float)x, (float)y, w, h},
               WHITE);

  ItemId iconItem = Item_ForBlock(bid);
  if (iconItem != ITEM_NONE) {
    ItemStack ist = {iconItem, 1, {0, 0}};
    DrawStackIcon(&ist, (float)x + pad, (float)y + pad, iconSize, false);
  }
  Color title = WHITE;
  DrawTextEx(Ui_Font(), lines[0],
             (Vector2){(float)x + textXOff, (float)y + pad}, Ui_Scale(20), 0,
             title);
  float yy = (float)y + pad + lineH0;
  for (int i = 1; i < lineCount; i++) {
    Ui_DrawTextMarkup(lines[i], (Vector2){(float)x + textXOff, yy},
                      Ui_Scale(20), LIGHTGRAY);
    yy += lineH;
  }
}

static void DrawPauseButton(Rectangle r, const char *label) {
  bool hot = CheckCollisionPointRec(GetMousePosition(), r);
  DrawRectangleRec(r,
                   hot ? (Color){80, 80, 90, 230} : (Color){40, 40, 50, 230});
  DrawRectangleLinesEx(r, 2, hot ? YELLOW : GRAY);
  Vector2 ts = MeasureTextEx(Ui_Font(), label, Ui_Scale(24), 0);
  DrawTextEx(
      Ui_Font(), label,
      (Vector2){r.x + (r.width - ts.x) * 0.5f, r.y + (r.height - ts.y) * 0.5f},
      Ui_Scale(24), 0, WHITE);
}

static void Game_DrawSettingsMenu(GameState *game) {
  SettingsLayout sl;
  SettingsLayout_Make(game, &sl);
  SettingsClampScroll(game, &sl);
  DrawRectangle(0, 0, game->w, game->h, (Color){0, 0, 0, 180});
  Ui_DrawPanel(UI_PANEL_MAIN, sl.panel, WHITE);

  const char *title = "Controls";
  float titleFs = Ui_Scale(30);
  Vector2 ts = MeasureTextEx(Ui_Font(), title, titleFs, 0);
  DrawTextEx(Ui_Font(), title,
             (Vector2){sl.panel.x + (sl.panel.width - ts.x) * 0.5f,
                       sl.panel.y + 16.0f},
             titleFs, 0, WHITE);

  SettingsRow rows[SETTINGS_ROW_MAX];
  int rowCount = SettingsBuildRows(game, &sl, rows, SETTINGS_ROW_MAX);
  Vector2 mouse = GetMousePosition();
  bool inList = CheckCollisionPointRec(mouse, sl.list);
  float fs = Ui_Scale(20);

  BeginScissorMode((int)sl.list.x, (int)sl.list.y, (int)sl.list.width,
                   (int)sl.list.height);
  for (int i = 0; i < rowCount; i++) {
    SettingsRow *row = &rows[i];
    if (row->rect.y + row->rect.height < sl.list.y ||
        row->rect.y > sl.list.y + sl.list.height)
      continue;
    if (row->header != NULL) {
      DrawTextEx(Ui_Font(), row->header,
                 (Vector2){row->rect.x + 8.0f, row->rect.y + 4.0f},
                 Ui_Scale(22), 0, (Color){255, 210, 90, 255});
      continue;
    }
    bool hot = inList && CheckCollisionPointRec(mouse, row->rect);
    bool capturing = game->keybindCapture == row->action;
    if (capturing)
      DrawRectangleRec(row->rect, (Color){70, 95, 150, 210});
    else if (hot)
      DrawRectangleRec(row->rect, (Color){55, 58, 78, 210});
    DrawTextEx(Ui_Font(), Input_ActionLabel((InputAction)row->action),
               (Vector2){row->rect.x + 8.0f, row->rect.y + 7.0f}, fs, 0, WHITE);
    const char *keyText =
        capturing ? "Press a key..."
                  : Input_ActionBindingText((InputAction)row->action);
    float kw = MeasureTextEx(Ui_Font(), keyText, fs, 0).x;
    DrawTextEx(Ui_Font(), keyText,
               (Vector2){row->rect.x + row->rect.width - kw - 8.0f,
                         row->rect.y + 7.0f},
               fs, 0, capturing ? (Color){255, 210, 90, 255} : LIGHTGRAY);
  }
  EndScissorMode();

  float contentH = SettingsContentHeight();
  if (contentH > sl.list.height) {
    float trackH = sl.list.height;
    float thumbH = trackH * trackH / contentH;
    if (thumbH < 20.0f)
      thumbH = 20.0f;
    float t = (float)game->keybindScroll / (contentH - trackH);
    float thumbY = sl.list.y + t * (trackH - thumbH);
    DrawRectangle((int)(sl.list.x + sl.list.width - 4.0f), (int)sl.list.y, 4,
                  (int)trackH, (Color){30, 31, 45, 200});
    DrawRectangle((int)(sl.list.x + sl.list.width - 4.0f), (int)thumbY, 4,
                  (int)thumbH, (Color){150, 150, 170, 220});
  }

  DrawPauseButton(sl.reset, "Reset All");
  DrawPauseButton(sl.back, "Back");
}

static void Game_DrawPauseMenu(GameState *game) {
  DrawRectangle(0, 0, game->w, game->h, (Color){0, 0, 0, 140});
  int pw = 420, ph = 330;
  int px = game->w / 2 - pw / 2, py = game->h / 2 - ph / 2;
  Ui_DrawPanel(UI_PANEL_MAIN,
               (Rectangle){(float)px, (float)py, (float)pw, (float)ph}, WHITE);
  const char *title = "Paused";
  Vector2 ts = MeasureTextEx(Ui_Font(), title, Ui_Scale(32), 0);
  DrawTextEx(Ui_Font(), title,
             (Vector2){(float)(game->w / 2) - ts.x * 0.5f, (float)py + 18},
             Ui_Scale(32), 0, WHITE);
  Rectangle resume, settings, saveExit;
  PauseMenuLayout(game, &resume, &settings, &saveExit);
  DrawPauseButton(resume, "Resume");
  DrawPauseButton(settings, "Controls");
  DrawPauseButton(saveExit, "Save & Exit");
}

static void DrawDebugOverlay(GameState *game) {
  if (!game->debugOverlay)
    return;
  int px = (int)game->player.camera.position.x;
  int py = (int)game->player.camera.position.y;
  int pz = (int)game->player.camera.position.z;
  int ccx = ChunkCoord(px);
  int ccz = ChunkCoord(pz);
  int lx = px - ccx * CHUNK_SIZE;
  int lz = pz - ccz * CHUNK_SIZE;
  char lines[24][160];
  int n = 0;
  snprintf(lines[n++], sizeof(lines[0]), "Providence Debug (F3)");
  snprintf(lines[n++], sizeof(lines[0]), "XYZ: %d / %d / %d", px, py, pz);
  snprintf(lines[n++], sizeof(lines[0]), "Block XYZ: %d / %d / %d",
           (int)floorf(game->player.camera.position.x),
           (int)floorf(game->player.camera.position.y),
           (int)floorf(game->player.camera.position.z));
  snprintf(lines[n++], sizeof(lines[0]), "Chunk: %d %d (local %d, %d)", ccx,
           ccz, lx, lz);
  {
    GasNodeInfo node;
    if (GasGen_NodeAt(game->world.seed, ccx, ccz, &node)) {
      Fluid *gf = Fluid_Get(node.fluid);
      snprintf(lines[n++], sizeof(lines[0]), "Gas Node: %s x%d",
               gf != NULL && gf->displayName != NULL ? gf->displayName : "?",
               node.richness);
    } else {
      snprintf(lines[n++], sizeof(lines[0]), "Gas Node: none");
    }
  }
  snprintf(lines[n++], sizeof(lines[0]), "Chunks Loaded: %d",
           game->world.drawCap);
  if (game->hasTarget) {
    int bx = (int)game->targetBlock.x;
    int by = (int)game->targetBlock.y;
    int bz = (int)game->targetBlock.z;
    BlockId bid = (BlockId)World_GetBlock(&game->world, bx, by, bz);
    BlockType *bt = Block_GetType(bid);
    snprintf(lines[n++], sizeof(lines[0]), "Target: %d / %d / %d", bx, by, bz);
    snprintf(lines[n++], sizeof(lines[0]), "Target Block ID: %u",
             (unsigned)bid);
    snprintf(lines[n++], sizeof(lines[0]), "Target Block: %s",
             bt != NULL && bt->name != NULL ? bt->name : "Unknown");
    if (bt != NULL) {
      snprintf(lines[n++], sizeof(lines[0]), "Target Hardness: %.1f",
               bt->hardness);
      snprintf(lines[n++], sizeof(lines[0]), "Target Tier: %s",
               VoltageTier_Name((VoltageTier)bt->minTier));
      snprintf(lines[n++], sizeof(lines[0]), "Target Solid: %s",
               bt->solid ? "yes" : "no");
      snprintf(lines[n++], sizeof(lines[0]), "Target Transparent: %s",
               bt->transparent ? "yes" : "no");
      if (bt->dropItemName != NULL)
        snprintf(lines[n++], sizeof(lines[0]), "Target Drop: %s",
                 bt->dropItemName);
      else if (bt->drop != BLOCK_AIR) {
        BlockType *dt = Block_GetType(bt->drop);
        snprintf(lines[n++], sizeof(lines[0]), "Target Drop: %s",
                 dt != NULL && dt->name != NULL ? dt->name : "?");
      }
      if (bt->machine != NULL)
        snprintf(lines[n++], sizeof(lines[0]), "Target Machine: %s",
                 bt->machine);
    }
  } else {
    snprintf(lines[n++], sizeof(lines[0]), "Target: none");
    snprintf(lines[n++], sizeof(lines[0]), "Target Block ID: -");
  }
  snprintf(lines[n++], sizeof(lines[0]), "FPS: %d", GetFPS());
  snprintf(lines[n++], sizeof(lines[0]), "Frame Time: %.2f ms",
           GetFrameTime() * 1000.0f);
  snprintf(lines[n++], sizeof(lines[0]), "Seed: %llu",
           (unsigned long long)game->world.seed);

  float fontSize = Ui_Scale(24);
  float lineH = fontSize + 4.0f;
  float pad = 10.0f;
  float maxW = 0.0f;
  for (int i = 0; i < n; i++) {
    float w = MeasureTextEx(Ui_Font(), lines[i], fontSize, 0).x;
    if (w > maxW)
      maxW = w;
  }
  Rectangle bg = {6.0f, 6.0f, maxW + pad * 2.0f, lineH * (float)n + pad * 2.0f};
  DrawRectangleRec(bg, (Color){0, 0, 0, 170});
  DrawRectangleLinesEx(bg, 1, (Color){120, 120, 140, 220});
  for (int i = 0; i < n; i++) {
    Color col = i == 0 ? YELLOW : WHITE;
    const char *sep = strstr(lines[i], ": ");
    if (sep != NULL) {
      int labelLen = (int)(sep - lines[i]) + 2;
      char label[64];
      if (labelLen >= (int)sizeof(label))
        labelLen = (int)sizeof(label) - 1;
      memcpy(label, lines[i], (size_t)labelLen);
      label[labelLen] = '\0';
      DrawTextEx(Ui_Font(), label,
                 (Vector2){bg.x + pad, bg.y + pad + i * lineH}, fontSize, 0,
                 (Color){170, 220, 255, 255});
      DrawTextEx(
          Ui_Font(), lines[i] + labelLen,
          (Vector2){bg.x + pad + MeasureTextEx(Ui_Font(), label, fontSize, 0).x,
                    bg.y + pad + i * lineH},
          fontSize, 0, col);
    } else {
      DrawTextEx(Ui_Font(), lines[i],
                 (Vector2){bg.x + pad, bg.y + pad + i * lineH}, fontSize, 0,
                 col);
    }
  }
}

static float GameTps(GameState *game);

typedef struct DebugDetailWindow {
  double start;
  int frames;
  float frameSum;
  float frameMin;
  float frameMax;
  float avg;
  float min;
  float max;
  uint64_t cpuUs;
  float cpuPct;
  float cpuMs;
} DebugDetailWindow;

static DebugDetailWindow debugDetail;

static void DebugDetailSample(void) {
  double now = GetTime();
  float frameMs = GetFrameTime() * 1000.0f;
  uint64_t cpuUs = Platform_ProcessCpuMicros();
  if (debugDetail.start == 0.0) {
    debugDetail.start = now;
    debugDetail.cpuUs = cpuUs;
    debugDetail.frameMin = frameMs;
    debugDetail.frameMax = frameMs;
  }
  debugDetail.frames++;
  debugDetail.frameSum += frameMs;
  if (frameMs < debugDetail.frameMin)
    debugDetail.frameMin = frameMs;
  if (frameMs > debugDetail.frameMax)
    debugDetail.frameMax = frameMs;
  double elapsed = now - debugDetail.start;
  if (elapsed < 0.5)
    return;
  debugDetail.avg = debugDetail.frameSum / (float)debugDetail.frames;
  debugDetail.min = debugDetail.frameMin;
  debugDetail.max = debugDetail.frameMax;
  if (debugDetail.cpuUs != 0 && cpuUs >= debugDetail.cpuUs) {
    uint64_t delta = cpuUs - debugDetail.cpuUs;
    debugDetail.cpuPct = (float)((double)delta / (elapsed * 1000000.0) * 100.0);
    debugDetail.cpuMs =
        (float)((double)delta / 1000.0 / (double)debugDetail.frames);
  } else {
    debugDetail.cpuPct = 0.0f;
    debugDetail.cpuMs = 0.0f;
  }
  debugDetail.cpuUs = cpuUs;
  debugDetail.start = now;
  debugDetail.frames = 0;
  debugDetail.frameSum = 0.0f;
  debugDetail.frameMin = 1e30f;
  debugDetail.frameMax = 0.0f;
}

static void DrawDebugDetailOverlay(GameState *game) {
  if (!game->debugDetailOverlay)
    return;
  DebugDetailSample();
  World *world = &game->world;
  double tickAvgMs = world->profileTickCount > 0
                         ? (double)world->profileTickUsTotal /
                               (double)world->profileTickCount / 1000.0
                         : 0.0;
  double machineAvgMs = world->profileTickCount > 0
                            ? (double)world->profileMachineUsTotal /
                                  (double)world->profileTickCount / 1000.0
                            : 0.0;
  float frameMs = GetFrameTime() * 1000.0f;
  float gpuMs = frameMs - debugDetail.cpuMs;
  if (gpuMs < 0.0f)
    gpuMs = 0.0f;
  float gpuPct = frameMs > 0.0f ? gpuMs / frameMs * 100.0f : 0.0f;
  int px = (int)game->player.camera.position.x;
  int py = (int)game->player.camera.position.y;
  int pz = (int)game->player.camera.position.z;
  int ccx = ChunkCoord(px);
  int ccz = ChunkCoord(pz);
  char lines[28][192];
  int n = 0;
  snprintf(lines[n++], sizeof(lines[0]), "Providence Debug Detail (F1)");
  snprintf(lines[n++], sizeof(lines[0]),
           "FPS: %d   Refresh: %d Hz   Size: %dx%d", GetFPS(),
           GetMonitorRefreshRate(GetCurrentMonitor()), game->w, game->h);
  snprintf(lines[n++], sizeof(lines[0]),
           "Frame: %.2f ms   Min: %.2f   Avg: %.2f   Max: %.2f", frameMs,
           debugDetail.min, debugDetail.avg, debugDetail.max);
  snprintf(lines[n++], sizeof(lines[0]),
           "CPU: %.1f%%   %.2f ms/frame   GPU/present: %.1f%%   %.2f ms",
           debugDetail.cpuPct, debugDetail.cpuMs, gpuPct, gpuMs);
  snprintf(lines[n++], sizeof(lines[0]),
           "Tick Hz: %.0f   TPS: %.1f   Tick: %.2f ms last   %.2f avg   "
           "%.2f max",
           world->tickHz, GameTps(game),
           (double)world->profileTickUsLast / 1000.0, tickAvgMs,
           (double)world->profileTickUsMax / 1000.0);
  snprintf(lines[n++], sizeof(lines[0]),
           "Machine tick: %.2f ms last   %.2f avg   %.2f max",
           (double)world->profileMachineUsLast / 1000.0, machineAvgMs,
           (double)world->profileMachineUsMax / 1000.0);
  snprintf(lines[n++], sizeof(lines[0]),
           "Ticks: %u scheduled   %u executed   %d queued",
           (unsigned)world->profileScheduledLast,
           (unsigned)world->profileExecutedLast, world->tickCount);
  snprintf(lines[n++], sizeof(lines[0]),
           "Chunks: %d loaded   %d drawn   render distance %d", world->count,
           world->drawCap, world->render_distance);
  snprintf(lines[n++], sizeof(lines[0]), "Autosave: %.2f ms   Minimap: %.2f ms",
           game->debugSaveMs, game->debugMapMs);
  snprintf(lines[n++], sizeof(lines[0]),
           "World: seed %llu   tick %llu   edits %d   drops %d",
           (unsigned long long)world->seed, (unsigned long long)world->tickTime,
           world->editCount, (int)arrlen(game->drops));
  snprintf(lines[n++], sizeof(lines[0]), "Player: %d / %d / %d", px, py, pz);
  snprintf(lines[n++], sizeof(lines[0]), "Chunk: %d %d   local %d %d", ccx, ccz,
           px - ccx * CHUNK_SIZE, pz - ccz * CHUNK_SIZE);
  if (game->hasTarget) {
    int bx = (int)game->targetBlock.x;
    int by = (int)game->targetBlock.y;
    int bz = (int)game->targetBlock.z;
    BlockId bid = (BlockId)World_GetBlock(world, bx, by, bz);
    BlockType *bt = Block_GetType(bid);
    snprintf(lines[n++], sizeof(lines[0]), "Target: %d / %d / %d   %s (id %u)",
             bx, by, bz, bt != NULL && bt->name != NULL ? bt->name : "Unknown",
             (unsigned)bid);
  } else {
    snprintf(lines[n++], sizeof(lines[0]), "Target: none");
  }

  float fontSize = Ui_Scale(18);
  float lineH = fontSize + 3.0f;
  float pad = 8.0f;
  float maxW = 0.0f;
  for (int i = 0; i < n; i++) {
    float w = MeasureTextEx(Ui_Font(), lines[i], fontSize, 0).x;
    if (w > maxW)
      maxW = w;
  }
  float bgW = maxW + pad * 2.0f;
  float bgH = lineH * (float)n + pad * 2.0f;
  float bgX = (float)game->w - bgW - 6.0f;
  float bgY = (float)game->h - bgH - 6.0f;
  if (bgY < 6.0f)
    bgY = 6.0f;
  Rectangle bg = {bgX, bgY, bgW, bgH};
  DrawRectangleRec(bg, (Color){0, 0, 0, 190});
  DrawRectangleLinesEx(bg, 1, (Color){120, 120, 140, 220});
  for (int i = 0; i < n; i++) {
    Color col = i == 0 ? YELLOW : WHITE;
    const char *sep = strstr(lines[i], ": ");
    if (sep != NULL) {
      int labelLen = (int)(sep - lines[i]) + 2;
      char label[64];
      if (labelLen >= (int)sizeof(label))
        labelLen = (int)sizeof(label) - 1;
      memcpy(label, lines[i], (size_t)labelLen);
      label[labelLen] = '\0';
      DrawTextEx(Ui_Font(), label,
                 (Vector2){bg.x + pad, bg.y + pad + i * lineH}, fontSize, 0,
                 (Color){170, 220, 255, 255});
      DrawTextEx(
          Ui_Font(), lines[i] + labelLen,
          (Vector2){bg.x + pad + MeasureTextEx(Ui_Font(), label, fontSize, 0).x,
                    bg.y + pad + i * lineH},
          fontSize, 0, col);
    } else {
      DrawTextEx(Ui_Font(), lines[i],
                 (Vector2){bg.x + pad, bg.y + pad + i * lineH}, fontSize, 0,
                 col);
    }
  }
}

void Game_DropGuiStack(GameState *game, ItemStack *stack, bool whole) {
  if (stack == NULL || stack->count == 0 || stack->id == ITEM_NONE)
    return;
  Vector3 facing = Vector3Normalize(Vector3Subtract(
      game->player.camera.target, game->player.camera.position));
  Vector3 pos = Vector3Add(
      game->player.camera.position,
      (Vector3){facing.x * 1.5f + 0.3f, -0.3f, facing.z * 1.5f + 0.3f});
  U128 want = whole ? stack->count : 1;
  uint64_t n = U128_ToU64(want);
  if (n == 0)
    return;
  DroppedItem *d = GameAllocDrop(game);
  d->pos = pos;
  d->vel = (Vector3){facing.x * 2.0f, 3.0f, facing.z * 2.0f};
  d->id = stack->id;
  d->count = n;
  d->fluid = want == stack->count ? stack->fluid : (FluidStack){0};
  d->durability = stack->durability;
  d->instanceId = stack->instanceId;
  d->rot = 0.0f;
  d->pickupDelay = 0.5f;
  d->active = true;
  stack->count -= n;
  if (stack->count == 0)
    ItemStack_Clear(stack);
}

static float GameTps(GameState *game) {
  static double windowStart = 0.0;
  static uint64_t ticksAtStart = 0;
  static float shown = 0.0f;
  double now = GetTime();
  if (windowStart == 0.0) {
    windowStart = now;
    ticksAtStart = game->world.tickTime;
  } else if (now - windowStart >= 0.5) {
    shown = (float)((double)(game->world.tickTime - ticksAtStart) /
                    (now - windowStart));
    windowStart = now;
    ticksAtStart = game->world.tickTime;
  }
  return shown;
}

static void Game_DrawQuestToast(GameState *game) {
  QuestToast *t = &game->questToast;
  if (t == NULL || !t->active)
    return;
  if (game->guiOpen && game->gui.screenKind == GUI_SCREEN_KIND_QUESTS) {
    t->active = false;
    return;
  }
  t->age += GetFrameTime();
  float total = t->hold + 0.35f;
  if (t->age >= total) {
    t->active = false;
    return;
  }
  float alpha = 1.0f;
  if (t->age < 0.15f)
    alpha = t->age / 0.15f;
  else if (t->age > t->hold)
    alpha = (total - t->age) / 0.35f;
  if (alpha < 0.0f)
    alpha = 0.0f;
  unsigned char a = (unsigned char)(alpha * 255.0f);
  float titleFs = Ui_Scale(44);
  float nameFs = Ui_Scale(28);
  float rewardFs = Ui_Scale(20);
  const char *title = "Quest Completed";
  Vector2 tSize = MeasureTextEx(Ui_Font(), title, titleFs, 0);
  Vector2 nSize = MeasureTextEx(Ui_Font(), t->questName, nameFs, 0);
  const char *prefix = "Rewards: ";
  char rewardLine[QUEST_TOAST_REWARD_MAX + 16];
  snprintf(rewardLine, sizeof(rewardLine), "%s%s", prefix, t->rewards);
  Vector2 rSize = MeasureTextEx(Ui_Font(), rewardLine, rewardFs, 0);
  float w = tSize.x;
  if (nSize.x > w) w = nSize.x;
  if (rSize.x > w) w = rSize.x;
  float pad = Ui_Scale(18);
  float h = tSize.y + Ui_Scale(8) + nameFs + Ui_Scale(6) + rewardFs + pad * 2.0f;
  w += pad * 2.0f;
  float x = ((float)game->w - w) * 0.5f;
  float y = (float)game->h * 0.18f;
  Color bg = {0, 0, 0, (unsigned char)(170.0f * alpha)};
  DrawRectangleRounded((Rectangle){x, y, w, h}, 0.2f, 6, bg);
  DrawRectangleRoundedLinesEx((Rectangle){x, y, w, h}, 0.2f, 6, 2.0f,
                             (Color){110, 220, 110, a});
  float cy = y + pad;
  DrawTextEx(Ui_Font(), title,
             (Vector2){x + (w - tSize.x) * 0.5f, cy}, titleFs, 0,
             (Color){120, 255, 120, a});
  cy += tSize.y + Ui_Scale(8);
  DrawTextEx(Ui_Font(), t->questName,
             (Vector2){x + (w - nSize.x) * 0.5f, cy}, nameFs, 0,
             (Color){255, 255, 255, a});
  cy += nameFs + Ui_Scale(6);
  DrawTextEx(Ui_Font(), rewardLine,
             (Vector2){x + (w - rSize.x) * 0.5f, cy}, rewardFs, 0,
             (Color){220, 220, 220, a});
}

void Game_Draw2D(GameState *game) {
  DrawDebugOverlay(game);
  DrawDebugDetailOverlay(game);
  int currentFPS = GetFPS();
  DrawTextEx(Ui_Font(), TextFormat("FPS: %i", currentFPS),
             (Vector2){(float)(10), (float)(10)}, Ui_Scale(20), 0, GREEN);
  DrawTextEx(Ui_Font(), TextFormat("TPS: %.0f", GameTps(game)),
             (Vector2){(float)(10), (float)(10) + Ui_Scale(20) + 4.0f},
             Ui_Scale(20), 0, GREEN);
  DrawTargetInfo(game);
  Game_DrawCursor(game);
  Game_DrawHotbar(game);
  if (game->invOpen)
    Game_DrawInventory(game);
  Commands_Draw(game);
  Minimap_Draw(game);
  StatsPanel_Draw(game);
  if (game->paused) {
    if (game->pauseSettingsOpen)
      Game_DrawSettingsMenu(game);
    else
      Game_DrawPauseMenu(game);
  }
  Game_DrawQuestToast(game);
  Gui_FlushTooltips();
}

void Game_Shutdown(GameState *game) {
  Game_Autosave(game);
  World_Unload(&game->world);
  Stats_Shutdown();
  GuiScreen_Free(&game->gui);
  Recipes_Shutdown();
  Machines_Shutdown();
  Minimap_Shutdown();
  Fluid_UnloadRegistry();
  Item_UnloadRegistry();
  Ui_UnloadFont();
  if (fogReady)
    UnloadShader(fogShader);
  CloseWindow();
}
