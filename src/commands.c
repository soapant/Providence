#include "commands.h"
#include "block.h"
#include "deps/stb_ds.h"
#include "energy_tier.h"
#include "game.h"
#include "input.h"
#include "gui.h"
#include "items.h"
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define CMD_TEXT_MAX 160
#define CMD_HISTORY_MAX 32
#define CMD_SUGGEST_MAX 64
#define CMD_SUGGEST_SHOW 8
#define CMD_SAVE_PATH "world.save"

typedef struct GameState GameState;
typedef void (*CmdExecFn)(GameState *game, const char *rest);
typedef int (*CmdSuggestFn)(GameState *game, const char *rest, const char **out,
                            int max, int *argOffset);

typedef struct {
  const char *name;
  const char *usage;
  const char *desc;
  CmdExecFn exec;
  CmdSuggestFn suggest;
} CommandDef;

static struct {
  bool open;
  char text[CMD_TEXT_MAX];
  int len;
  char history[CMD_HISTORY_MAX][CMD_TEXT_MAX];
  int histCount;
  int histPos;
  char savedEdit[CMD_TEXT_MAX];
  int sel;
  char message[256];
  bool msgError;
  double msgUntil;
} cmd;

static const char *suggestOut[CMD_SUGGEST_MAX];
static int suggestCount;
static int suggestArgStart;
static bool suggestIsCommand;

static void CmdSay(bool error, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(cmd.message, sizeof(cmd.message), fmt, ap);
  va_end(ap);
  cmd.msgError = error;
  cmd.msgUntil = GetTime() + 3.0;
}

static const char *SkipSpaces(const char *p) {
  while (*p == ' ')
    p++;
  return p;
}

static int NextToken(const char **p, char *tok, size_t cap) {
  const char *s = SkipSpaces(*p);
  if (*s == '\0') {
    *p = s;
    return -1;
  }
  size_t n = 0;
  while (s[n] && s[n] != ' ') {
    if (tok != NULL && n + 1 < cap)
      tok[n] = s[n];
    n++;
  }
  if (tok != NULL && cap > 0)
    tok[n < cap ? n : cap - 1] = '\0';
  *p = s + n;
  return (int)n;
}

static bool TokenEqualsCI(const char *tok, int tokLen, const char *word) {
  return (int)strlen(word) == tokLen &&
         strncasecmp(tok, word, (size_t)tokLen) == 0;
}

static bool PrefixMatchesCI(const char *candidate, const char *prefix) {
  size_t n = strlen(prefix);
  return strncasecmp(candidate, prefix, n) == 0 && candidate[0] != '\0';
}

static ItemId ResolveItemName(const char *name) {
  ItemId id = Item_FromName(name);
  if (id != ITEM_NONE)
    return id;
  char buf[CMD_TEXT_MAX];
  snprintf(buf, sizeof(buf), "%s", name);
  for (char *p = buf; *p; p++)
    if (*p == '_')
      *p = ' ';
  if (strcmp(buf, name) != 0)
    return Item_FromName(buf);
  return ITEM_NONE;
}

static BlockId ResolveBlockName(const char *name) {
  BlockId id = Block_FromName(name);
  if (id != BLOCK_AIR)
    return id;
  char buf[CMD_TEXT_MAX];
  snprintf(buf, sizeof(buf), "%s", name);
  for (char *p = buf; *p; p++)
    if (*p == '_')
      *p = ' ';
  if (strcmp(buf, name) != 0)
    return Block_FromName(buf);
  return BLOCK_AIR;
}

static int SplitTokens(const char *rest, char toks[][64], int maxToks) {
  const char *p = rest;
  int n = 0;
  while (n < maxToks) {
    char tok[64];
    if (NextToken(&p, tok, sizeof(tok)) < 0)
      break;
    snprintf(toks[n], 64, "%s", tok);
    n++;
  }
  return n;
}

static bool AllDigits(const char *s) {
  if (*s == '\0')
    return false;
  for (; *s; s++)
    if (!isdigit((unsigned char)*s))
      return false;
  return true;
}

static void JoinTokens(char toks[][64], int count, char *out, size_t cap) {
  size_t len = 0;
  if (cap == 0)
    return;
  out[0] = '\0';
  for (int i = 0; i < count; i++) {
    int n = snprintf(out + len, cap - len, "%s%s", i ? " " : "", toks[i]);
    if (n < 0)
      break;
    len += (size_t)n < cap - len ? (size_t)n : cap - len - 1;
    if (len >= cap - 1)
      break;
  }
}

static bool ParseCoord(const char *tok, double cur, double *out) {
  if (tok[0] == '~') {
    if (tok[1] == '\0') {
      *out = cur;
      return true;
    }
    char *end = NULL;
    double v = strtod(tok + 1, &end);
    if (end == tok + 1 || *end != '\0')
      return false;
    *out = cur + v;
    return true;
  }
  char *end = NULL;
  double v = strtod(tok, &end);
  if (end == tok || *end != '\0')
    return false;
  *out = v;
  return true;
}

static void SpawnOverflowDrop(GameState *game, ItemId id, uint64_t count) {
  if (id == ITEM_NONE || count == 0)
    return;
  int n = (int)arrlen(game->drops);
  DroppedItem *d = NULL;
  for (int i = 0; i < n; i++) {
    if (!game->drops[i].active) {
      d = &game->drops[i];
      break;
    }
  }
  if (d == NULL) {
    DroppedItem empty = {0};
    arrpush(game->drops, empty);
    d = &game->drops[arrlen(game->drops) - 1];
  }
  float yaw = game->player.yaw;
  Vector3 pos = game->player.camera.position;
  pos.x += -sinf(yaw) * 1.5f;
  pos.z += -cosf(yaw) * 1.5f;
  pos.y += 0.5f;
  d->pos = pos;
  d->vel = (Vector3){0.0f, 3.0f, 0.0f};
  d->id = id;
  d->count = count;
  d->fluid = (FluidStack){0};
  d->durability = 0;
  d->instanceId = 0;
  d->rot = 0.0f;
  d->pickupDelay = 0.5f;
  d->active = true;
}

static uint64_t GiveItems(GameState *game, ItemId id, uint64_t count) {
  Item *it = Item_Get(id);
  if (it == NULL || count == 0)
    return count;
  uint64_t maxs = (uint64_t)ItemStack_Max(id);
  U128 remaining = count;
  for (int i = 0; i < INV_SLOTS && remaining > 0; i++) {
    ItemStack *s = &game->mainInv[i];
    if (s->count > 0 && s->id == id && s->fluid.id == FLUID_NONE &&
        s->count < maxs) {
      U128 move = maxs - s->count < remaining ? maxs - s->count : remaining;
      s->count += move;
      remaining -= move;
    }
  }
  for (int i = 0; i < INV_SLOTS && remaining > 0; i++) {
    ItemStack *s = &game->mainInv[i];
    if (s->count == 0) {
      U128 place = maxs < remaining ? (U128)maxs : remaining;
      *s = (ItemStack){id, place, {FLUID_NONE, 0}, it->durability};
      remaining -= place;
    }
  }
  if (remaining > 0) {
    while (remaining > 0) {
      uint64_t place = U128_ToU64(maxs < remaining ? (U128)maxs : remaining);
      SpawnOverflowDrop(game, id, place);
      remaining -= place;
    }
    return 0;
  }
  return U128_ToU64(remaining);
}

static int SuggestItems(GameState *game, const char *rest, const char **out,
                        int max, int *argOffset) {
  (void)game;
  *argOffset = 0;
  int n = 0;
  for (int i = 1; i < (int)Item_Count() && n < max; i++) {
    Item *it = Item_Get((ItemId)i);
    if (it == NULL || it->name == NULL || it->name[0] == '\0')
      continue;
    if (PrefixMatchesCI(it->name, rest) ||
        (it->displayName != NULL && PrefixMatchesCI(it->displayName, rest)))
      out[n++] = it->name;
  }
  return n;
}

static int SuggestBlocks(GameState *game, const char *rest, const char **out,
                         int max, int *argOffset) {
  (void)game;
  *argOffset = 0;
  int n = 0;
  for (int b = 1; b < (int)Block_Count() && n < max; b++) {
    BlockType *bt = Block_GetType((BlockId)b);
    if (bt == NULL || bt->name == NULL || bt->name[0] == '\0')
      continue;
    if (PrefixMatchesCI(bt->name, rest))
      out[n++] = bt->name;
  }
  return n;
}

static int SuggestSetblockArg(GameState *game, const char *rest,
                              const char **out, int max, int *argOffset) {
  const char *p = rest;
  char tok[64];
  for (int i = 0; i < 3; i++) {
    if (NextToken(&p, tok, sizeof(tok)) < 0)
      return 0;
  }
  const char *argStart = SkipSpaces(p);
  int offset = (int)(argStart - rest);
  int dummy = 0;
  int n = SuggestBlocks(game, argStart, out, max, &dummy);
  *argOffset = offset;
  return n;
}

static int SuggestTiers(GameState *game, const char *rest, const char **out,
                        int max, int *argOffset) {
  (void)game;
  *argOffset = 0;
  char prefix[64];
  snprintf(prefix, sizeof(prefix), "%s", rest);
  char *sp = strchr(prefix, ' ');
  if (sp != NULL)
    *sp = '\0';
  int n = 0;
  for (int t = 0; t < VOLT_COUNT && n < max; t++) {
    const char *tn = VoltageTier_Name((VoltageTier)t);
    if (tn != NULL && PrefixMatchesCI(tn, prefix))
      out[n++] = tn;
  }
  return n;
}

static void CmdHelp(GameState *game, const char *rest);
static int SuggestHelpArg(GameState *game, const char *rest, const char **out,
                          int max, int *argOffset);

static void CmdGive(GameState *game, const char *rest) {
  char toks[16][64];
  int ntok = SplitTokens(rest, toks, 16);
  if (ntok == 0) {
    CmdSay(true, "Usage: /give <item> [count]");
    return;
  }
  uint64_t count = 1;
  int nameToks = ntok;
  if (ntok >= 2 && AllDigits(toks[ntok - 1])) {
    count = strtoull(toks[ntok - 1], NULL, 10);
    nameToks = ntok - 1;
    if (count == 0) {
      CmdSay(true, "Count must be at least 1");
      return;
    }
  }
  char name[CMD_TEXT_MAX];
  JoinTokens(toks, nameToks, name, sizeof(name));
  ItemId id = ResolveItemName(name);
  if (id == ITEM_NONE) {
    CmdSay(true, "Unknown item '%s'", name);
    return;
  }
  GiveItems(game, id, count);
  Item *it = Item_Get(id);
  CmdSay(false, "Gave %llu x %s", (unsigned long long)count,
         it != NULL && it->displayName ? it->displayName : name);
}

static void CmdClear(GameState *game, const char *rest) {
  char name[CMD_TEXT_MAX];
  name[0] = '\0';
  ItemId id = ITEM_NONE;
  const char *trimmed = SkipSpaces(rest);
  if (trimmed[0] != '\0') {
    char toks[16][64];
    int ntok = SplitTokens(rest, toks, 16);
    JoinTokens(toks, ntok, name, sizeof(name));
    id = ResolveItemName(name);
    if (id == ITEM_NONE) {
      CmdSay(true, "Unknown item '%s'", name);
      return;
    }
  }
  U128 removed = 0;
  for (int i = 0; i < INV_SLOTS; i++) {
    if (game->mainInv[i].count > 0 &&
        (id == ITEM_NONE || game->mainInv[i].id == id)) {
      removed += game->mainInv[i].count;
      game->mainInv[i] = (ItemStack){0};
    }
  }
  for (int i = 0; i < 9; i++) {
    if (game->craftInv[i].count > 0 &&
        (id == ITEM_NONE || game->craftInv[i].id == id)) {
      removed += game->craftInv[i].count;
      game->craftInv[i] = (ItemStack){0};
    }
  }
  if (id == ITEM_NONE || game->cursorStack.id == id) {
    removed += game->cursorStack.count;
    game->cursorStack = (ItemStack){0};
  }
  char removedText[48];
  U128_Format(removedText, sizeof(removedText), removed);
  if (id == ITEM_NONE)
    CmdSay(false, "Cleared inventory (%s items)", removedText);
  else
    CmdSay(false, "Cleared %s x %s", removedText, name);
}

static void CmdTp(GameState *game, const char *rest) {
  char toks[3][64];
  if (SplitTokens(rest, toks, 3) < 3) {
    CmdSay(true, "Usage: /tp <x> <y> <z>");
    return;
  }
  Vector3 cur = game->player.camera.position;
  double x, y, z;
  if (!ParseCoord(toks[0], cur.x, &x) || !ParseCoord(toks[1], cur.y, &y) ||
      !ParseCoord(toks[2], cur.z, &z)) {
    CmdSay(true, "Invalid coordinates");
    return;
  }
  Player_SetPose(&game->player, (Vector3){(float)x, (float)y, (float)z},
                 game->player.yaw, game->player.pitch);
  CmdSay(false, "Teleported to %.1f %.1f %.1f", x, y, z);
}

static void CmdSetblock(GameState *game, const char *rest) {
  const char *p = rest;
  char toks[3][64];
  for (int i = 0; i < 3; i++) {
    if (NextToken(&p, toks[i], 64) < 0) {
      CmdSay(true, "Usage: /setblock <x> <y> <z> <block>");
      return;
    }
  }
  const char *blockName = SkipSpaces(p);
  if (blockName[0] == '\0') {
    CmdSay(true, "Usage: /setblock <x> <y> <z> <block>");
    return;
  }
  char name[CMD_TEXT_MAX];
  char btoks[16][64];
  int ntok = SplitTokens(blockName, btoks, 16);
  JoinTokens(btoks, ntok, name, sizeof(name));
  BlockId bid = ResolveBlockName(name);
  if (bid == BLOCK_AIR) {
    CmdSay(true, "Unknown block '%s'", name);
    return;
  }
  Vector3 eye = game->player.camera.position;
  Vector3 cur = {eye.x, eye.y - game->player.eyeHeight, eye.z};
  double x, y, z;
  if (!ParseCoord(toks[0], cur.x, &x) || !ParseCoord(toks[1], cur.y, &y) ||
      !ParseCoord(toks[2], cur.z, &z)) {
    CmdSay(true, "Invalid coordinates");
    return;
  }
  int bx = (int)floor(x), bz = (int)floor(z);
  int by = toks[1][0] == '~' ? (int)floor(y - 0.001) : (int)floor(y);
  World_SetBlock(&game->world, bx, by, bz, bid);
  CmdSay(false, "Set block at %d %d %d to %s", bx, by, bz, name);
}

static void TrimHomeName(const char *rest, char *out, size_t cap) {
  const char *s = SkipSpaces(rest);
  snprintf(out, cap, "%s", s);
  size_t n = strlen(out);
  while (n > 0 && out[n - 1] == ' ')
    out[--n] = '\0';
}

static int SuggestHomes(GameState *game, const char *rest, const char **out,
                        int max, int *argOffset) {
  *argOffset = 0;
  int n = 0;
  int count = game->world.homeCount;
  if (count > WORLD_HOME_SLOTS)
    count = WORLD_HOME_SLOTS;
  for (int i = 0; i < count && n < max; i++)
    if (PrefixMatchesCI(game->world.homes[i].name, rest))
      out[n++] = game->world.homes[i].name;
  return n;
}

static void CmdSethome(GameState *game, const char *rest) {
  char name[WORLD_HOME_NAME_MAX];
  TrimHomeName(rest, name, sizeof(name));
  if (name[0] == '\0') {
    CmdSay(true, "Usage: /sethome <name>");
    return;
  }
  Vector3 pos = game->player.camera.position;
  if (!World_SetHome(&game->world, name, pos)) {
    CmdSay(true, "Could not set home '%s' (list full?)", name);
    return;
  }
  CmdSay(false, "Home '%s' set to %.1f %.1f %.1f", name, pos.x, pos.y, pos.z);
}

static void CmdTphome(GameState *game, const char *rest) {
  char name[WORLD_HOME_NAME_MAX];
  TrimHomeName(rest, name, sizeof(name));
  if (name[0] == '\0') {
    CmdSay(true, "Usage: /tphome <name>");
    return;
  }
  Vector3 pos;
  if (!World_GetHome(&game->world, name, &pos)) {
    CmdSay(true, "No home named '%s'", name);
    return;
  }
  Player_SetPose(&game->player, pos, game->player.yaw, game->player.pitch);
  CmdSay(false, "Teleported to home '%s'", name);
}

static void CmdTech(GameState *game, const char *rest) {
  char toks[1][64];
  if (SplitTokens(rest, toks, 1) < 1) {
    CmdSay(true, "Usage: /tech <tier>");
    return;
  }
  const VoltageTierDef *td = VoltageTier_Find(toks[0]);
  if (td == NULL) {
    CmdSay(true, "Unknown tier '%s'", toks[0]);
    return;
  }
  World_SetTechTier(&game->world, (uint8_t)td->tier);
  CmdSay(false, "Tech tier set to %s", VoltageTier_Name(td->tier));
}

static void CmdStacksize(GameState *game, const char *rest) {
  char toks[1][64];
  if (SplitTokens(rest, toks, 1) < 1) {
    CmdSay(true, "Usage: /stacksize <1-2147483647|default>");
    return;
  }
  if (strcmp(toks[0], "default") == 0) {
    game->world.stackSizeOverride = 0;
    Item_ApplyStackSize(0);
    CmdSay(false, "Stack sizes reset to defaults");
    return;
  }
  if (!AllDigits(toks[0])) {
    CmdSay(true, "Usage: /stacksize <1-2147483647|default>");
    return;
  }
  long long v = strtoll(toks[0], NULL, 10);
  if (v < 1 || v > 2147483647LL) {
    CmdSay(true, "Stack size must be between 1 and 2147483647");
    return;
  }
  game->world.stackSizeOverride = (uint32_t)v;
  Item_ApplyStackSize((uint32_t)v);
  CmdSay(false, "Stack size set to %ld for all items", v);
}

static void CmdTickrate(GameState *game, const char *rest) {
  char toks[1][64];
  if (SplitTokens(rest, toks, 1) < 1) {
    CmdSay(true, "Usage: /tickrate <ticks per second>");
    return;
  }
  char *end = NULL;
  double v = strtod(toks[0], &end);
  if (end == toks[0] || *end != '\0' || !(v > 0.0) || v > 10000.0) {
    CmdSay(true, "Tick rate must be a number between 0 and 10000");
    return;
  }
  game->world.tickHz = (float)v;
  game->world.tickAccum = 0.0f;
  CmdSay(false, "Tick rate set to %.2f Hz", v);
}

static void CmdTime(GameState *game, const char *rest) {
  char toks[1][64];
  if (SplitTokens(rest, toks, 1) < 1 || !AllDigits(toks[0])) {
    CmdSay(true, "Usage: /time <ticks>");
    return;
  }
  game->world.tickTime = strtoull(toks[0], NULL, 10);
  CmdSay(false, "World time set to %llu",
         (unsigned long long)game->world.tickTime);
}

static void CmdVersion(GameState *game, const char *rest) {
  (void)game;
  (void)rest;
  CmdSay(false, "Providence dev build");
}

static void CmdSave(GameState *game, const char *rest) {
  (void)rest;
  bool ok =
      World_Save(&game->world, game->player.camera.position, game->player.yaw,
                 game->player.pitch, CMD_SAVE_PATH, game->mainInv, INV_SLOTS,
                 game->craftInv, 9, &game->cursorStack, game->hotbarSlot);
  CmdSay(!ok, ok ? "Saved world" : "Failed to save world");
}

static const CommandDef commands[] = {
    {"clear", "/clear [item]", "Clear inventory, or one item type", CmdClear,
     SuggestItems},
    {"give", "/give <item> [count]", "Give yourself an item", CmdGive,
     SuggestItems},
    {"help", "/help [command]", "List commands or show usage", CmdHelp,
     SuggestHelpArg},
    {"save", "/save", "Save the world now", CmdSave, NULL},
    {"setblock", "/setblock <x> <y> <z> <block>", "Place a block", CmdSetblock,
     SuggestSetblockArg},
    {"sethome", "/sethome <name>", "Store current position as a home",
     CmdSethome, NULL},
    {"stacksize", "/stacksize <1-2147483647|default>",
     "Set max stack size for all items", CmdStacksize, NULL},
    {"tech", "/tech <tier>", "Set science/tech tier", CmdTech, SuggestTiers},
    {"tickrate", "/tickrate <ticks per second>",
     "Set how many world ticks run per second", CmdTickrate, NULL},
    {"time", "/time <ticks>", "Set world tick counter", CmdTime, NULL},
    {"tp", "/tp <x> <y> <z>", "Teleport (~ = relative)", CmdTp, NULL},
    {"tphome", "/tphome <name>", "Teleport to a stored home", CmdTphome,
     SuggestHomes},
    {"version", "/version", "Show version", CmdVersion, NULL},
};

static const CommandDef *FindCommand(const char *name, int nameLen) {
  for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++)
    if (TokenEqualsCI(name, nameLen, commands[i].name))
      return &commands[i];
  return NULL;
}

static void CmdHelp(GameState *game, const char *rest) {
  (void)game;
  char toks[1][64];
  if (SplitTokens(rest, toks, 1) >= 1) {
    const CommandDef *def = FindCommand(toks[0], (int)strlen(toks[0]));
    if (def == NULL) {
      CmdSay(true, "Unknown command '%s'", toks[0]);
      return;
    }
    CmdSay(false, "%s - %s", def->usage, def->desc);
    return;
  }
  char list[256];
  list[0] = '\0';
  for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
    snprintf(list + strlen(list), sizeof(list) - strlen(list), "%s%s",
             i ? ", " : "", commands[i].name);
  }
  CmdSay(false, "Commands: %s", list);
}

static int SuggestHelpArg(GameState *game, const char *rest, const char **out,
                          int max, int *argOffset) {
  (void)game;
  *argOffset = 0;
  char prefix[64];
  snprintf(prefix, sizeof(prefix), "%s", rest);
  char *sp = strchr(prefix, ' ');
  if (sp != NULL)
    *sp = '\0';
  int n = 0;
  for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]) && n < max; i++)
    if (PrefixMatchesCI(commands[i].name, prefix))
      out[n++] = commands[i].name;
  return n;
}

static void ComputeSuggestions(GameState *game) {
  suggestCount = 0;
  suggestIsCommand = false;
  suggestArgStart = cmd.len;
  const char *body = cmd.text[0] == '/' ? cmd.text + 1 : cmd.text;
  int bodyOff = (int)(body - cmd.text);
  const char *sp = strchr(body, ' ');
  if (sp == NULL) {
    const char *prefix = SkipSpaces(body);
    if (prefix == body + strlen(body) && prefix != body)
      return;
    suggestArgStart = (int)(prefix - cmd.text);
    suggestIsCommand = true;
    for (size_t i = 0; i < sizeof(commands) / sizeof(commands[0]) &&
                       suggestCount < CMD_SUGGEST_MAX;
         i++)
      if (PrefixMatchesCI(commands[i].name, prefix))
        suggestOut[suggestCount++] = commands[i].name;
    if (cmd.sel >= suggestCount)
      cmd.sel = suggestCount > 0 ? suggestCount - 1 : 0;
    return;
  }
  int nameLen = (int)(sp - body);
  while (nameLen > 0 && body[0] == ' ') {
    body++;
    bodyOff++;
    nameLen--;
  }
  const CommandDef *def = FindCommand(body, nameLen);
  if (def == NULL || def->suggest == NULL)
    return;
  const char *rest = SkipSpaces(sp);
  int argOffset = 0;
  suggestCount =
      def->suggest(game, rest, suggestOut, CMD_SUGGEST_MAX, &argOffset);
  suggestArgStart = (int)(rest - cmd.text) + argOffset;
  if (cmd.sel >= suggestCount)
    cmd.sel = suggestCount > 0 ? suggestCount - 1 : 0;
  (void)bodyOff;
}

static void ReplaceArg(const char *replacement) {
  int tail = cmd.len - suggestArgStart;
  int replLen = (int)strlen(replacement);
  if (suggestArgStart + replLen >= CMD_TEXT_MAX - 1)
    return;
  (void)tail;
  snprintf(cmd.text + suggestArgStart, CMD_TEXT_MAX - suggestArgStart, "%s",
           replacement);
  cmd.len = suggestArgStart + replLen;
}

static void ApplyTabCompletion(void) {
  if (suggestCount <= 0)
    return;
  int curLen = cmd.len - suggestArgStart;
  int common = (int)strlen(suggestOut[0]);
  for (int i = 1; i < suggestCount; i++) {
    int n = 0;
    while (suggestOut[0][n] && suggestOut[i][n] &&
           suggestOut[0][n] == suggestOut[i][n])
      n++;
    if (n < common)
      common = n;
  }
  if (common > curLen) {
    char buf[CMD_TEXT_MAX];
    snprintf(buf, sizeof(buf), "%.*s", common, suggestOut[0]);
    ReplaceArg(buf);
    return;
  }
  cmd.sel = (cmd.sel + 1) % suggestCount;
  ReplaceArg(suggestOut[cmd.sel]);
  if (suggestIsCommand) {
    const CommandDef *def =
        FindCommand(suggestOut[cmd.sel], (int)strlen(suggestOut[cmd.sel]));
    if (def != NULL && cmd.len < CMD_TEXT_MAX - 1) {
      cmd.text[cmd.len++] = ' ';
      cmd.text[cmd.len] = '\0';
    }
  }
}

static void HistoryPrev(void) {
  if (cmd.histCount <= 0)
    return;
  if (cmd.histPos < 0)
    snprintf(cmd.savedEdit, sizeof(cmd.savedEdit), "%s", cmd.text);
  if (cmd.histPos < 0 || cmd.histPos > 0)
    cmd.histPos = cmd.histPos < 0 ? cmd.histCount - 1 : cmd.histPos - 1;
  snprintf(cmd.text, sizeof(cmd.text), "%s", cmd.history[cmd.histPos]);
  cmd.len = (int)strlen(cmd.text);
  cmd.sel = 0;
}

static void HistoryNext(void) {
  if (cmd.histPos < 0)
    return;
  cmd.histPos++;
  if (cmd.histPos >= cmd.histCount) {
    cmd.histPos = -1;
    snprintf(cmd.text, sizeof(cmd.text), "%s", cmd.savedEdit);
  } else {
    snprintf(cmd.text, sizeof(cmd.text), "%s", cmd.history[cmd.histPos]);
  }
  cmd.len = (int)strlen(cmd.text);
  cmd.sel = 0;
}

static void ExecuteText(GameState *game, const char *text) {
  const char *body = text[0] == '/' ? text + 1 : text;
  body = SkipSpaces(body);
  if (body[0] == '\0')
    return;
  const char *sp = strchr(body, ' ');
  int nameLen = sp != NULL ? (int)(sp - body) : (int)strlen(body);
  const CommandDef *def = FindCommand(body, nameLen);
  if (def == NULL) {
    char name[64];
    snprintf(name, sizeof(name), "%.*s", nameLen, body);
    CmdSay(true, "Unknown command '%s'. Type /help", name);
    return;
  }
  const char *rest = sp != NULL ? SkipSpaces(sp) : body + nameLen;
  def->exec(game, rest);
}

bool Commands_IsOpen(void) { return cmd.open; }

bool Commands_Update(GameState *game) {
  if (!cmd.open) {
    if (Input_ActionPressed(INPUT_COMMAND) && !game->guiSearchActive) {
      cmd.open = true;
      cmd.text[0] = '/';
      cmd.text[1] = '\0';
      cmd.len = 1;
      cmd.histPos = -1;
      cmd.sel = 0;
    }
    return false;
  }
  if (Input_ActionPressed(INPUT_CANCEL)) {
    cmd.open = false;
    return true;
  }
  ComputeSuggestions(game);
  if (Input_ActionPressed(INPUT_COMMAND_COMPLETE)) {
    ApplyTabCompletion();
    ComputeSuggestions(game);
  } else if (Input_ActionPressed(INPUT_LIST_UP)) {
    if (suggestCount > 0)
      cmd.sel = (cmd.sel + suggestCount - 1) % suggestCount;
    else
      HistoryPrev();
  } else if (Input_ActionPressed(INPUT_LIST_DOWN)) {
    if (suggestCount > 0)
      cmd.sel = (cmd.sel + 1) % suggestCount;
    else
      HistoryNext();
  }
  if (Input_ActionPressed(INPUT_TEXT_SUBMIT) ||
      Input_ActionPressed(INPUT_TEXT_SUBMIT_KP)) {
    char toRun[CMD_TEXT_MAX];
    snprintf(toRun, sizeof(toRun), "%s", cmd.text);
    if (cmd.len > 1 && (cmd.histCount == 0 ||
                        strcmp(cmd.history[cmd.histCount - 1], toRun) != 0)) {
      if (cmd.histCount >= CMD_HISTORY_MAX) {
        memmove(&cmd.history[0], &cmd.history[1],
                (CMD_HISTORY_MAX - 1) * sizeof(cmd.history[0]));
        cmd.histCount = CMD_HISTORY_MAX - 1;
      }
      snprintf(cmd.history[cmd.histCount++], CMD_TEXT_MAX, "%s", toRun);
    }
    cmd.open = false;
    cmd.histPos = -1;
    ExecuteText(game, toRun);
    return false;
  }
  if ((Input_ActionPressed(INPUT_TEXT_BACKSPACE) ||
       Input_ActionPressedRepeat(INPUT_TEXT_BACKSPACE)) &&
      cmd.len > 1) {
    cmd.text[--cmd.len] = '\0';
    cmd.sel = 0;
  }
  int ch;
  while ((ch = GetCharPressed()) != 0) {
    if ((ch == 8 || ch == 127) && cmd.len > 1) {
      cmd.text[--cmd.len] = '\0';
      cmd.sel = 0;
    } else if (ch >= 32 && ch < 127 && cmd.len < CMD_TEXT_MAX - 1) {
      cmd.text[cmd.len++] = (char)ch;
      cmd.text[cmd.len] = '\0';
      cmd.sel = 0;
    }
  }
  return false;
}

void Commands_Draw(GameState *game) {
  float fontSize = Ui_Scale(24);
  float smallSize = Ui_Scale(22);
  float lineH = fontSize * 1.3f;
  float pad = 8.0f;
  float x = 12.0f;
  bool msgVisible = cmd.message[0] != '\0' && GetTime() < cmd.msgUntil;
  int shown = 0;
  if (cmd.open) {
    ComputeSuggestions(game);
    shown = suggestCount < CMD_SUGGEST_SHOW ? suggestCount : CMD_SUGGEST_SHOW;
  }
  int lines = (msgVisible ? 1 : 0) + (cmd.open ? shown + 1 : 0);
  if (lines <= 0)
    return;
  float boxW = 760.0f;
  if (msgVisible) {
    float w = MeasureTextEx(Ui_Font(), cmd.message, fontSize, 0).x + pad * 2;
    if (w > boxW)
      boxW = w;
  }
  if (cmd.open) {
    float wi = MeasureTextEx(Ui_Font(), cmd.text, fontSize, 0).x + pad * 2 + 12;
    if (wi > boxW)
      boxW = wi;
    for (int i = 0; i < shown; i++) {
      float w =
          MeasureTextEx(Ui_Font(), suggestOut[i], smallSize, 0).x + pad * 2;
      if (w > boxW)
        boxW = w;
    }
  }
  float boxH = (float)lines * lineH + pad * 2;
  float y = (float)game->h - boxH - 10.0f;
  DrawRectangle((int)x, (int)y, (int)boxW, (int)boxH, (Color){0, 0, 0, 190});
  DrawRectangleLinesEx((Rectangle){x, y, boxW, boxH}, 1,
                       (Color){170, 170, 170, 255});
  float cy = y + pad;
  if (msgVisible) {
    DrawTextEx(Ui_Font(), cmd.message, (Vector2){x + pad, cy}, fontSize, 0,
               cmd.msgError ? RED : (Color){150, 255, 150, 255});
    cy += lineH;
  }
  if (cmd.open) {
    for (int i = 0; i < shown; i++) {
      DrawTextEx(Ui_Font(), suggestOut[i], (Vector2){x + pad, cy + 2},
                 smallSize, 0, i == cmd.sel ? YELLOW : LIGHTGRAY);
      cy += lineH;
    }
    float textW = MeasureTextEx(Ui_Font(), cmd.text, fontSize, 0).x;
    DrawTextEx(Ui_Font(), cmd.text, (Vector2){x + pad, cy}, fontSize, 0, WHITE);
    if ((int)(GetTime() * 2.0) % 2 == 0)
      DrawRectangle((int)(x + pad + textW + 2), (int)(cy + 2), 2, (int)fontSize,
                    WHITE);
  }
}
