#include "quests.h"
#include "input.h"
#include "block.h"
#include "deps/stb_ds.h"
#include "fluids.h"
#include "items.h"
#include "quest_screen.h"
#include "save_io.h"
#include "world.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static void QuestToastPush(GameState *game, const Quest *q) {
  if (game == NULL || q == NULL)
    return;
  if (game->guiOpen && game->gui.screenKind == GUI_SCREEN_KIND_QUESTS)
    return;
  QuestToast *t = &game->questToast;
  memset(t, 0, sizeof(*t));
  snprintf(t->questName, sizeof(t->questName), "%s", q->name);
  char *out = t->rewards;
  size_t cap = sizeof(t->rewards);
  size_t n = 0;
  for (int r = 0; r < q->rewardCount && n + 1 < cap; r++) {
    const QuestReward *rw = &q->rewards[r];
    if (rw->type == QUEST_REWARD_CHOICE) {
      int w = snprintf(out + n, cap - n, "%sChoice reward", n ? ", " : "");
      if (w < 0)
        break;
      n += (size_t)w < cap - n ? (size_t)w : cap - n - 1;
      continue;
    }
    for (int o = 0; o < rw->optionCount && n + 1 < cap; o++) {
      const Item *it = Item_Get(rw->options[o]);
      int w = snprintf(out + n, cap - n, "%s%g %s", n ? ", " : "",
                       rw->optionCounts[o], it != NULL ? it->name : "?");
      if (w < 0)
        break;
      n += (size_t)w < cap - n ? (size_t)w : cap - n - 1;
    }
  }
  if (n == 0)
    snprintf(t->rewards, sizeof(t->rewards), "No rewards");
  t->age = 0.0f;
  t->hold = 4.0f;
  t->active = true;
}

typedef struct {
  char *str;
  int chapter;
} PendingQuest;

static QuestChapter *chapters = NULL;
static Quest *quests = NULL;
static PendingQuest *pending = NULL;
static int currentChapter = -1;

static char *Trim(char *s) {
  while (*s != '\0' && isspace((unsigned char)*s))
    s++;
  size_t n = strlen(s);
  while (n > 0 && isspace((unsigned char)s[n - 1]))
    s[--n] = '\0';
  return s;
}

static void CopyStr(char *dst, size_t cap, const char *src) {
  if (cap == 0)
    return;
  if (src == NULL)
    src = "";
  size_t n = strlen(src);
  if (n >= cap)
    n = cap - 1;
  memcpy(dst, src, n);
  dst[n] = '\0';
}

int Quests_ChapterCount(void) { return (int)arrlenu(chapters); }

const QuestChapter *Quests_ChapterByIndex(int index) {
  if (index < 0 || index >= Quests_ChapterCount())
    return NULL;
  return &chapters[index];
}

int Quests_Count(void) { return (int)arrlenu(quests); }

const Quest *Quests_ByIndex(int index) {
  if (index < 0 || index >= Quests_Count())
    return NULL;
  return &quests[index];
}

int Quests_FindIndex(const char *id) {
  if (id == NULL)
    return -1;
  for (int i = 0; i < Quests_Count(); i++)
    if (strcmp(quests[i].id, id) == 0)
      return i;
  return -1;
}

int Quests_ChapterQuestCount(int chapter) {
  int n = 0;
  for (int i = 0; i < Quests_Count(); i++)
    if (quests[i].chapter == chapter)
      n++;
  return n;
}

int Quests_NodeForQuest(const QuestGraphNode *nodes, int count, int quest) {
  if (nodes == NULL || quest < 0)
    return -1;
  for (int i = 0; i < count; i++)
    if (nodes[i].quest == quest)
      return i;
  return -1;
}

int Quests_LayoutChapter(int chapter, QuestGraphNode *out, int max) {
  if (out == NULL || max <= 0)
    return 0;
  int n = 0;
  for (int i = 0; i < Quests_Count() && n < max; i++) {
    if (quests[i].chapter != chapter)
      continue;
    out[n].quest = i;
    out[n].x = 0;
    out[n].y = 0;
    n++;
  }
  if (n == 0)
    return 0;
  int *depth = calloc((size_t)n, sizeof(int));
  int *row = calloc((size_t)n, sizeof(int));
  if (depth == NULL || row == NULL) {
    free(depth);
    free(row);
    return n;
  }
  for (int pass = 0; pass < n; pass++) {
    bool changed = false;
    for (int i = 0; i < n; i++) {
      const Quest *q = &quests[out[i].quest];
      for (int d = 0; d < q->depCount; d++) {
        int di = Quests_NodeForQuest(out, n, q->depIndex[d]);
        if (di < 0 || di == i)
          continue;
        if (depth[i] < depth[di] + 1) {
          depth[i] = depth[di] + 1;
          changed = true;
        }
      }
    }
    if (!changed)
      break;
  }
  int maxDepth = 0;
  for (int i = 0; i < n; i++)
    if (depth[i] > maxDepth)
      maxDepth = depth[i];
  for (int col = 0; col <= maxDepth; col++) {
    int colNodes[256];
    int colCount = 0;
    for (int i = 0; i < n && colCount < 256; i++)
      if (depth[i] == col)
        colNodes[colCount++] = i;
    float bary[256];
    for (int k = 0; k < colCount; k++) {
      const Quest *q = &quests[out[colNodes[k]].quest];
      float sum = 0.0f;
      int deps = 0;
      for (int d = 0; d < q->depCount; d++) {
        int di = Quests_NodeForQuest(out, n, q->depIndex[d]);
        if (di >= 0 && depth[di] < col) {
          sum += (float)row[di];
          deps++;
        }
      }
      bary[k] = deps > 0 ? sum / (float)deps : (float)colNodes[k];
    }
    for (int a = 1; a < colCount; a++) {
      int node = colNodes[a];
      float key = bary[a];
      int b = a - 1;
      while (b >= 0 && bary[b] > key) {
        colNodes[b + 1] = colNodes[b];
        bary[b + 1] = bary[b];
        b--;
      }
      colNodes[b + 1] = node;
      bary[b + 1] = key;
    }
    for (int k = 0; k < colCount; k++)
      row[colNodes[k]] = k;
  }
  for (int i = 0; i < n; i++) {
    out[i].x = depth[i] * 72;
    out[i].y = row[i] * 56;
  }
  for (int i = 0; i < n; i++) {
    const Quest *q = &quests[out[i].quest];
    if (!q->hasPos)
      continue;
    out[i].x = (int)lroundf(q->posX * 72.0f);
    out[i].y = (int)lroundf(q->posY * 56.0f);
  }
  for (int i = 0; i < n; i++) {
    if (quests[out[i].quest].hasPos)
      continue;
    bool moved;
    do {
      moved = false;
      for (int j = 0; j < n; j++) {
        if (j == i || out[j].x != out[i].x || out[j].y != out[i].y)
          continue;
        if (quests[out[j].quest].hasPos || j < i) {
          out[i].y += 56;
          moved = true;
          break;
        }
      }
    } while (moved);
  }
  free(depth);
  free(row);
  return n;
}

void Quests_SetChapter(const char *id, const char *name, const char *icon,
                       VoltageTier minTier) {
  QuestChapter c;
  memset(&c, 0, sizeof(c));
  CopyStr(c.id, sizeof(c.id), id);
  CopyStr(c.name, sizeof(c.name), name);
  CopyStr(c.iconName, sizeof(c.iconName), icon);
  c.minTier = (uint8_t)minTier;
  arrpush(chapters, c);
  currentChapter = Quests_ChapterCount() - 1;
}

bool Quests_RegisterQuest(const char *str) {
  if (str == NULL || currentChapter < 0)
    return false;
  PendingQuest p = {strdup(str), currentChapter};
  if (p.str == NULL)
    return false;
  arrpush(pending, p);
  return true;
}

static int ParseCountAndName(char *text, double *countOut, char **nameOut) {
  char *p = text;
  while (*p != '\0' && isspace((unsigned char)*p))
    p++;
  char *end = NULL;
  double count = strtod(p, &end);
  if (end == p || count <= 0.0)
    return 0;
  p = end;
  while (*p != '\0' && isspace((unsigned char)*p))
    p++;
  if (*p == '\0')
    return 0;
  *countOut = count;
  *nameOut = p;
  return 1;
}

static void ParseTasks(char *list, Quest *q) {
  char *save = NULL;
  for (char *tok = strtok_r(list, ";", &save); tok != NULL;
       tok = strtok_r(NULL, ";", &save)) {
    tok = Trim(tok);
    if (*tok == '\0')
      continue;
    if (q->taskCount >= QUEST_MAX_TASKS)
      break;
    if (strcmp(tok, "check") == 0 || strcmp(tok, "checkbox") == 0) {
      QuestTask qt = {0};
      qt.type = QUEST_TASK_CHECKBOX;
      qt.item = ITEM_NONE;
      qt.count = 1;
      q->tasks[q->taskCount++] = qt;
      continue;
    }
    char *p = tok;
    while (*p != '\0' && !isspace((unsigned char)*p))
      p++;
    if (*p == '\0')
      continue;
    *p++ = '\0';
    uint8_t type;
    if (strcmp(tok, "have") == 0)
      type = QUEST_TASK_HAVE;
    else if (strcmp(tok, "consume") == 0)
      type = QUEST_TASK_CONSUME;
    else
      continue;
    double count = 0;
    char *name = NULL;
    if (!ParseCountAndName(p, &count, &name))
      continue;
    QuestTask qt = {0};
    qt.type = type;
    qt.item = ITEM_NONE;
    qt.count = count;
    if (strncmp(name, "tag:", 4) == 0 || strncmp(name, "#", 1) == 0) {
      const char *tag = name[0] == '#' ? name + 1 : name + 4;
      snprintf(qt.tag, sizeof(qt.tag), "%s", tag);
    } else {
      qt.item = Item_FromName(name);
      if (qt.item == ITEM_NONE) {
        fprintf(stderr, "[quests] unknown task item '%s'\n", name);
        continue;
      }
    }
    q->tasks[q->taskCount++] = qt;
  }
}

static void ParseRewards(char *list, Quest *q) {
  char *save = NULL;
  for (char *tok = strtok_r(list, ";", &save); tok != NULL;
       tok = strtok_r(NULL, ";", &save)) {
    tok = Trim(tok);
    if (*tok == '\0')
      continue;
    if (q->rewardCount >= QUEST_MAX_REWARDS)
      break;
    QuestReward rw;
    memset(&rw, 0, sizeof(rw));
    if (strncmp(tok, "choice ", 7) == 0) {
      rw.type = QUEST_REWARD_CHOICE;
      char *save2 = NULL;
      for (char *opt = strtok_r(tok + 7, ",", &save2); opt != NULL;
           opt = strtok_r(NULL, ",", &save2)) {
        opt = Trim(opt);
        double count = 0;
        char *name = NULL;
        if (!ParseCountAndName(opt, &count, &name))
          continue;
        ItemId id = Item_FromName(name);
        if (id == ITEM_NONE) {
          fprintf(stderr, "[quests] unknown reward item '%s'\n", name);
          continue;
        }
        if (rw.optionCount >= QUEST_CHOICE_MAX)
          break;
        rw.options[rw.optionCount] = id;
        rw.optionCounts[rw.optionCount] = count;
        rw.optionCount++;
      }
      if (rw.optionCount > 0)
        q->rewards[q->rewardCount++] = rw;
    } else {
      double count = 0;
      char *name = NULL;
      if (!ParseCountAndName(tok, &count, &name))
        continue;
      ItemId id = Item_FromName(name);
      if (id == ITEM_NONE) {
        fprintf(stderr, "[quests] unknown reward item '%s'\n", name);
        continue;
      }
      rw.type = QUEST_REWARD_ITEM;
      rw.optionCount = 1;
      rw.options[0] = id;
      rw.optionCounts[0] = count;
      q->rewards[q->rewardCount++] = rw;
    }
  }
}

static void ParseQuest(char *str, int chapter) {
  char *buf = strdup(str);
  if (buf == NULL)
    return;
  char *segments[32];
  int segCount = 0;
  char *p = buf;
  while (segCount < 32) {
    segments[segCount++] = p;
    char *bar = strchr(p, '|');
    if (bar == NULL)
      break;
    *bar = '\0';
    p = bar + 1;
  }
  if (segCount < 2) {
    free(buf);
    return;
  }
  Quest q;
  memset(&q, 0, sizeof(q));
  q.chapter = chapter;
  q.minTier = chapters[chapter].minTier;
  q.icon = ITEM_NONE;
  q.scale = 1.0f;
  q.repeatable = false;
  q.repeatCooldownSec = 0.0f;
  for (int i = 0; i < QUEST_MAX_DEPS; i++)
    q.depIndex[i] = -1;
  CopyStr(q.id, sizeof(q.id), Trim(segments[0]));
  CopyStr(q.name, sizeof(q.name), Trim(segments[1]));
  for (int i = 2; i < segCount; i++) {
    char *seg = Trim(segments[i]);
    if (strncmp(seg, "icon:", 5) == 0) {
      q.icon = Item_FromName(Trim(seg + 5));
    } else if (strncmp(seg, "dep:", 4) == 0) {
      char *save = NULL;
      for (char *dep = strtok_r(seg + 4, ",", &save); dep != NULL;
           dep = strtok_r(NULL, ",", &save)) {
        dep = Trim(dep);
        if (*dep == '\0' || q.depCount >= QUEST_MAX_DEPS)
          continue;
        CopyStr(q.depIds[q.depCount], QUEST_ID_MAX, dep);
        q.depCount++;
      }
    } else if (strncmp(seg, "tier:", 5) == 0) {
      const VoltageTierDef *td = VoltageTier_Find(Trim(seg + 5));
      if (td != NULL)
        q.minTier = (uint8_t)td->tier;
    } else if (strncmp(seg, "sci:", 4) == 0) {
      const VoltageTierDef *td = VoltageTier_Find(Trim(seg + 4));
      if (td != NULL)
        q.minTier = (uint8_t)td->tier;
    } else if (strncmp(seg, "pos:", 4) == 0) {
      float px = 0.0f, py = 0.0f;
      if (sscanf(seg + 4, "%f,%f", &px, &py) == 2) {
        q.posX = px;
        q.posY = py;
        q.hasPos = true;
      }
    } else if (strncmp(seg, "scale:", 6) == 0) {
      float sc = 1.0f;
      if (sscanf(seg + 6, "%f", &sc) == 1 && sc > 0.0f)
        q.scale = sc;
    } else if (strcmp(seg, "repeatable") == 0 ||
               strcmp(seg, "repeatable:true") == 0 ||
               strcmp(seg, "repeatable:1") == 0) {
      q.repeatable = true;
      if (q.repeatCooldownSec <= 0.0f)
        q.repeatCooldownSec = 1.0f;
    } else if (strncmp(seg, "repeatable:", 11) == 0) {
      q.repeatable = true;
      q.repeatCooldownSec = 1.0f;
      float sec = 0.0f;
      if (sscanf(seg + 11, "%f", &sec) == 1 && sec > 0.0f)
        q.repeatCooldownSec = sec;
    } else if (strncmp(seg, "cooldown:", 9) == 0) {
      float sec = 0.0f;
      if (sscanf(seg + 9, "%f", &sec) == 1 && sec > 0.0f)
        q.repeatCooldownSec = sec;
    } else if (strncmp(seg, "tasks:", 6) == 0) {
      ParseTasks(seg + 6, &q);
    } else if (strncmp(seg, "rewards:", 8) == 0) {
      ParseRewards(seg + 8, &q);
    } else if (strncmp(seg, "desc:", 5) == 0) {
      CopyStr(q.desc, sizeof(q.desc), Trim(seg + 5));
    } else {
      fprintf(stderr, "[quests] unknown field '%s'\n", seg);
    }
  }
  if (q.id[0] == '\0') {
    free(buf);
    return;
  }
  if (q.icon == ITEM_NONE && q.taskCount > 0)
    q.icon = q.tasks[0].item;
  arrpush(quests, q);
  free(buf);
}

void Quests_InitRegistry(void) {
  for (int i = 0; i < Quests_ChapterCount(); i++)
    chapters[i].icon = Item_FromName(chapters[i].iconName);
  for (size_t i = 0; i < arrlenu(pending); i++) {
    ParseQuest(pending[i].str, pending[i].chapter);
    free(pending[i].str);
  }
  arrfree(pending);
  pending = NULL;
  for (int i = 0; i < Quests_Count(); i++) {
    Quest *q = &quests[i];
    for (int d = 0; d < q->depCount; d++)
      q->depIndex[d] = Quests_FindIndex(q->depIds[d]);
  }
}

bool Quests_ChapterVisible(const struct World *world, const QuestChapter *c) {
  if (c == NULL)
    return false;
  uint8_t tier = world != NULL ? world->techTier : 0;
  return c->minTier <= tier;
}

bool Quests_IsCompleted(const struct World *world, int index) {
  if (world == NULL || index < 0 || index >= Quests_Count())
    return false;
  for (int i = 0; i < world->questProgressCount; i++)
    if (strcmp(world->questProgress[i].id, quests[index].id) == 0)
      return (world->questProgress[i].flags & QUEST_PROGRESS_DONE) != 0;
  return false;
}

bool Quests_IsClaimed(const struct World *world, int index) {
  if (world == NULL || index < 0 || index >= Quests_Count())
    return false;
  for (int i = 0; i < world->questProgressCount; i++)
    if (strcmp(world->questProgress[i].id, quests[index].id) == 0)
      return (world->questProgress[i].flags & QUEST_PROGRESS_CLAIMED) != 0;
  return false;
}

bool Quests_IsUnlocked(const struct World *world, int index) {
  if (index < 0 || index >= Quests_Count())
    return false;
  const Quest *q = &quests[index];
  if (q->chapter < 0 || q->chapter >= Quests_ChapterCount())
    return false;
  if (!Quests_ChapterVisible(world, &chapters[q->chapter]))
    return false;
  uint8_t tier = world != NULL ? world->techTier : 0;
  if (q->minTier > tier)
    return false;
  for (int d = 0; d < q->depCount; d++) {
    if (q->depIndex[d] < 0 || !Quests_IsCompleted(world, q->depIndex[d]))
      return false;
  }
  return true;
}

static struct QuestProgress *ProgressFind(struct World *world, const char *id) {
  if (world == NULL || id == NULL)
    return NULL;
  for (int i = 0; i < world->questProgressCount; i++)
    if (strcmp(world->questProgress[i].id, id) == 0)
      return &world->questProgress[i];
  return NULL;
}

static struct QuestProgress *ProgressEnsure(struct World *world,
                                            const char *id) {
  if (world == NULL || id == NULL)
    return NULL;
  struct QuestProgress *p = ProgressFind(world, id);
  if (p != NULL)
    return p;
  if (world->questProgressCount >= world->questProgressCap) {
    int cap = world->questProgressCap > 0 ? world->questProgressCap * 2 : 16;
    struct QuestProgress *grown =
        realloc(world->questProgress, (size_t)cap * sizeof(*grown));
    if (grown == NULL)
      return NULL;
    world->questProgress = grown;
    world->questProgressCap = cap;
  }
  p = &world->questProgress[world->questProgressCount++];
  memset(p, 0, sizeof(*p));
  CopyStr(p->id, sizeof(p->id), id);
  return p;
}

bool Quests_TaskChecked(const struct World *world, int quest, int task) {
  if (world == NULL || quest < 0 || quest >= Quests_Count() || task < 0 ||
      task >= QUEST_MAX_TASKS)
    return false;
  for (int i = 0; i < world->questProgressCount; i++)
    if (strcmp(world->questProgress[i].id, quests[quest].id) == 0)
      return (world->questProgress[i].checkedMask & (1u << task)) != 0;
  return false;
}

bool Quests_SetTaskChecked(GameState *game, int quest, int task, bool checked) {
  if (game == NULL || quest < 0 || quest >= Quests_Count() || task < 0 ||
      task >= QUEST_MAX_TASKS)
    return false;
  if (quests[quest].tasks[task].type != QUEST_TASK_CHECKBOX)
    return false;
  struct QuestProgress *p = ProgressEnsure(&game->world, quests[quest].id);
  if (p == NULL)
    return false;
  if (checked)
    p->checkedMask |= (uint8_t)(1u << task);
  else
    p->checkedMask &= (uint8_t)~(1u << task);
  return true;
}

static uint64_t QuestCooldownTicks(const Quest *q) {
  if (q == NULL || q->repeatCooldownSec <= 0.0f)
    return 0;
  return (uint64_t)(q->repeatCooldownSec * (float)TICK_HZ + 0.5f);
}

float Quests_RepeatCooldownRemaining(const struct World *world, int index) {
  if (world == NULL || index < 0 || index >= Quests_Count())
    return 0.0f;
  const Quest *q = &quests[index];
  uint64_t cd = QuestCooldownTicks(q);
  if (!q->repeatable || cd == 0)
    return 0.0f;
  for (int i = 0; i < world->questProgressCount; i++) {
    if (strcmp(world->questProgress[i].id, q->id) != 0)
      continue;
    uint64_t last = world->questProgress[i].lastClaimTick;
    if (last == 0)
      return 0.0f;
    uint64_t now = world->tickTime;
    if (now < last + cd)
      return (float)(last + cd - now) / (float)TICK_HZ;
    return 0.0f;
  }
  return 0.0f;
}

static bool QuestCooldownReady(const struct World *world, int index) {
  return Quests_RepeatCooldownRemaining(world, index) <= 0.0f;
}

uint64_t Quests_HaveCount(const ItemStack *inv, int invCount, ItemId item) {
  if (inv == NULL || item == ITEM_NONE)
    return 0;
  U128 total = 0;
  for (int i = 0; i < invCount; i++)
    if (inv[i].id == item)
      total = U128_Add(total, inv[i].count);
  return U128_ToU64(total);
}

uint64_t Quests_HaveCountTag(const ItemStack *inv, int invCount,
                             const char *tag) {
  if (inv == NULL || tag == NULL || tag[0] == '\0')
    return 0;
  U128 total = 0;
  for (int i = 0; i < invCount; i++) {
    if (inv[i].id == ITEM_NONE)
      continue;
    if (Item_HasTag(inv[i].id, tag))
      total = U128_Add(total, inv[i].count);
  }
  return U128_ToU64(total);
}

uint64_t Quests_TaskHaveCount(const ItemStack *inv, int invCount,
                              const QuestTask *t) {
  if (t == NULL)
    return 0;
  if (t->tag[0] != '\0')
    return Quests_HaveCountTag(inv, invCount, t->tag);
  return Quests_HaveCount(inv, invCount, t->item);
}

static U128 InvTakeTag(ItemStack *inv, int count, const char *tag,
                       U128 amount) {
  if (inv == NULL || tag == NULL || tag[0] == '\0' || amount == 0)
    return 0;
  U128 remaining = amount;
  U128 taken = 0;
  for (int i = 0; i < count && remaining > 0; i++) {
    if (inv[i].id == ITEM_NONE || !Item_HasTag(inv[i].id, tag))
      continue;
    U128 give = inv[i].count < remaining ? inv[i].count : remaining;
    inv[i].count = inv[i].count - give;
    remaining = remaining - give;
    taken = taken + give;
    if (inv[i].count == 0)
      ItemStack_Clear(&inv[i]);
  }
  return taken;
}

void Quests_Evaluate(GameState *game) {
  if (game == NULL)
    return;
  for (int i = 0; i < Quests_Count(); i++) {
    const Quest *q = &quests[i];
    if (Quests_IsCompleted(&game->world, i))
      continue;
    if (!Quests_IsUnlocked(&game->world, i))
      continue;
    if (q->repeatable && !QuestCooldownReady(&game->world, i))
      continue;
    bool ok = true;
    bool needsSubmit = false;
    for (int t = 0; t < q->taskCount && ok; t++) {
      if (q->tasks[t].type == QUEST_TASK_CHECKBOX) {
        if (!Quests_TaskChecked(&game->world, i, t))
          ok = false;
        continue;
      }
      if (q->tasks[t].type == QUEST_TASK_CONSUME)
        needsSubmit = true;
      if ((double)Quests_TaskHaveCount(game->mainInv, INV_SLOTS, &q->tasks[t]) +
              1e-9 <
          q->tasks[t].count)
        ok = false;
    }
    if (!ok || needsSubmit)
      continue;
    struct QuestProgress *p = ProgressEnsure(&game->world, q->id);
    if (p != NULL) {
      p->flags |= QUEST_PROGRESS_DONE;
      QuestToastPush(game, q);
    }
  }
}

bool Quests_Submit(GameState *game, int index) {
  if (game == NULL || index < 0 || index >= Quests_Count())
    return false;
  const Quest *q = &quests[index];
  if (Quests_IsCompleted(&game->world, index))
    return false;
  if (!Quests_IsUnlocked(&game->world, index))
    return false;
  if (q->repeatable && !QuestCooldownReady(&game->world, index))
    return false;
  for (int t = 0; t < q->taskCount; t++) {
    if (q->tasks[t].type == QUEST_TASK_CHECKBOX) {
      if (!Quests_TaskChecked(&game->world, index, t))
        return false;
      continue;
    }
    if ((double)Quests_TaskHaveCount(game->mainInv, INV_SLOTS, &q->tasks[t]) +
            1e-9 <
        q->tasks[t].count)
      return false;
  }
  for (int t = 0; t < q->taskCount; t++) {
    if (q->tasks[t].type != QUEST_TASK_CONSUME)
      continue;
    if (q->tasks[t].tag[0] != '\0')
      InvTakeTag(game->mainInv, INV_SLOTS, q->tasks[t].tag,
                 (U128)(uint64_t)q->tasks[t].count);
    else
      Inv_Take(game->mainInv, INV_SLOTS, q->tasks[t].item,
               (U128)(uint64_t)q->tasks[t].count);
  }
  struct QuestProgress *p = ProgressEnsure(&game->world, q->id);
  if (p == NULL)
    return false;
  p->flags |= QUEST_PROGRESS_DONE;
  if (q->repeatable) {
    p->flags &= (uint8_t)~QUEST_PROGRESS_CLAIMED;
    p->checkedMask = 0;
  }
  QuestToastPush(game, q);
  return true;
}

bool Quests_Claim(GameState *game, int index, int choice) {
  if (game == NULL || index < 0 || index >= Quests_Count())
    return false;
  const Quest *q = &quests[index];
  if (!Quests_IsCompleted(&game->world, index) ||
      Quests_IsClaimed(&game->world, index))
    return false;
  if (q->repeatable && !QuestCooldownReady(&game->world, index))
    return false;
  ItemStack granted[QUEST_MAX_REWARDS];
  int grantedCount = 0;
  for (int r = 0; r < q->rewardCount; r++) {
    const QuestReward *rw = &q->rewards[r];
    int opt = 0;
    if (rw->type == QUEST_REWARD_CHOICE) {
      if (choice < 0 || choice >= rw->optionCount)
        return false;
      opt = choice;
    }
    granted[grantedCount++] = (ItemStack){
        rw->options[opt], (U128)(uint64_t)rw->optionCounts[opt], {0, 0}};
  }
  ItemStack tmp[INV_SLOTS];
  memcpy(tmp, game->mainInv, sizeof(tmp));
  for (int i = 0; i < grantedCount; i++)
    if (!Inv_Add(tmp, INV_SLOTS, granted[i]))
      return false;
  memcpy(game->mainInv, tmp, sizeof(tmp));
  struct QuestProgress *p = ProgressEnsure(&game->world, q->id);
  if (p == NULL)
    return false;
  p->flags |= QUEST_PROGRESS_CLAIMED;
  p->choice = choice >= 0 ? (uint8_t)choice : 0;
  if (q->repeatable) {
    p->flags &= (uint8_t)~(QUEST_PROGRESS_DONE | QUEST_PROGRESS_CLAIMED);
    p->checkedMask = 0;
    p->lastClaimTick = game->world.tickTime;
  }
  return true;
}

bool Quests_CanClaim(GameState *game, int index, int choice) {
  if (game == NULL || index < 0 || index >= Quests_Count())
    return false;
  const Quest *q = &quests[index];
  if (!Quests_IsCompleted(&game->world, index) ||
      Quests_IsClaimed(&game->world, index))
    return false;
  if (q->repeatable && !QuestCooldownReady(&game->world, index))
    return false;
  ItemStack tmp[INV_SLOTS];
  memcpy(tmp, game->mainInv, sizeof(tmp));
  for (int r = 0; r < q->rewardCount; r++) {
    const QuestReward *rw = &q->rewards[r];
    int opt = 0;
    if (rw->type == QUEST_REWARD_CHOICE) {
      if (choice < 0 || choice >= rw->optionCount)
        return false;
      opt = choice;
    }
    ItemStack add = {
        rw->options[opt], (U128)(uint64_t)rw->optionCounts[opt], {0, 0}};
    if (!Inv_Add(tmp, INV_SLOTS, add))
      return false;
  }
  return true;
}

int Quest_QueryPrint(const char *name) {
  int idx = Quests_FindIndex(name);
  if (idx < 0) {
    fprintf(stderr, "no quest '%s'\n", name);
    return 1;
  }
  const Quest *q = &quests[idx];
  const QuestChapter *ch = Quests_ChapterByIndex(q->chapter);
  printf("quest: %s\n", q->id);
  printf("name: %s\n", q->name);
  printf("chapter: %s\n", ch != NULL ? ch->id : "");
  printf("tier: %s\n", VoltageTier_Name((VoltageTier)q->minTier));
  printf("repeatable: %s\n", q->repeatable ? "yes" : "no");
  printf("description: %s\n", q->desc);
  if (q->hasPos)
    printf("position: %g,%g\n", q->posX, q->posY);
  printf("repeatable: %s\n", q->repeatable ? "yes" : "no");
  if (q->repeatable)
    printf("cooldown: %gs\n", q->repeatCooldownSec);
  printf("deps:");
  for (int d = 0; d < q->depCount; d++)
    printf(" %s", q->depIds[d]);
  printf("\n");
  printf("tasks:\n");
  for (int t = 0; t < q->taskCount; t++) {
    if (q->tasks[t].type == QUEST_TASK_CHECKBOX) {
      printf("  check\n");
      continue;
    }
    const Item *it = Item_Get(q->tasks[t].item);
    printf("  %s %g %s\n",
           q->tasks[t].type == QUEST_TASK_CONSUME ? "consume" : "have",
           q->tasks[t].count, it != NULL ? it->name : "?");
  }
  printf("rewards:\n");
  for (int r = 0; r < q->rewardCount; r++) {
    const QuestReward *rw = &q->rewards[r];
    printf("  %s", rw->type == QUEST_REWARD_CHOICE ? "choice" : "item");
    for (int o = 0; o < rw->optionCount; o++) {
      const Item *it = Item_Get(rw->options[o]);
      printf(" %g %s", rw->optionCounts[o], it != NULL ? it->name : "?");
    }
    printf("\n");
  }
  return 0;
}

bool Quests_SaveWrite(struct World *world, uint32_t *len, unsigned char **data,
                      void *ud) {
  (void)ud;
  *len = 0;
  *data = NULL;
  if (world == NULL || world->questProgressCount <= 0)
    return true;
  SaveBuf b;
  SaveBuf_Init(&b);
  SaveBuf_U32(&b, 3);
  SaveBuf_U32(&b, (uint32_t)world->questProgressCount);
  for (int i = 0; i < world->questProgressCount; i++) {
    SaveBuf_Str(&b, world->questProgress[i].id);
    SaveBuf_U8(&b, world->questProgress[i].flags);
    SaveBuf_U8(&b, world->questProgress[i].choice);
    SaveBuf_U8(&b, world->questProgress[i].checkedMask);
    SaveBuf_U64(&b, world->questProgress[i].lastClaimTick);
  }
  if (!b.ok) {
    SaveBuf_Free(&b);
    return false;
  }
  *data = b.data;
  *len = (uint32_t)b.len;
  return true;
}

bool Quests_SaveRead(struct World *world, const unsigned char *data,
                     uint32_t len, void *ud) {
  (void)ud;
  if (world == NULL || data == NULL || len < 8)
    return false;
  SaveCursor c = SaveCursor_Init(data, len);
  uint32_t version = 0, count = 0;
  if (!SaveCursor_U32(&c, &version) ||
      (version != 1 && version != 2 && version != 3) ||
      !SaveCursor_U32(&c, &count))
    return false;
  world->questProgressCount = 0;
  for (uint32_t i = 0; i < count; i++) {
    char id[QUEST_ID_MAX];
    uint8_t flags = 0, choice = 0, checkedMask = 0;
    uint64_t lastClaimTick = 0;
    if (!SaveCursor_Str(&c, id, sizeof(id)) || !SaveCursor_U8(&c, &flags) ||
        !SaveCursor_U8(&c, &choice))
      return false;
    if (version >= 2 && !SaveCursor_U8(&c, &checkedMask))
      return false;
    if (version >= 3 && !SaveCursor_U64(&c, &lastClaimTick))
      return false;
    struct QuestProgress *p = ProgressEnsure(world, id);
    if (p == NULL)
      return false;
    p->flags = flags;
    p->choice = choice;
    p->checkedMask = checkedMask;
    p->lastClaimTick = lastClaimTick;
  }
  return true;
}

static bool QuestBookUse(Item *item, ItemStack *stack, GameState *game,
                         int button, bool holding) {
  (void)item;
  (void)stack;
  (void)holding;
  if (button != ITEM_USE_RIGHT)
    return false;
  return QuestScreen_Open(game);
}

static bool QuestKeybind(GameState *game, void *user) {
  (void)user;
  if (game->guiOpen && game->gui.screenKind == GUI_SCREEN_KIND_QUESTS) {
    QuestScreen_Close(game);
    return true;
  }
  return QuestScreen_Open(game);
}

void Quests_Init(void) {
  World_RegisterSaveSection("quests", Quests_SaveWrite, Quests_SaveRead, NULL);
  InputAction action = Input_RegisterAction(
      "world.quests", "Quest Book", "World",
      INPUT_CTX_WORLD | INPUT_CTX_INVENTORY, Input_KeyFromName("`"), 0);
  if (action != INPUT_ACTION_INVALID)
    Input_RegisterKeybind(action, KEYBIND_CTX_WORLD | KEYBIND_CTX_INVENTORY,
                          QuestKeybind, NULL);
  ItemDef def = {0};
  def.name = "Quest Book";
  def.displayName = "Quest Book";
  def.icon = "assets/item/quest_book.png";
  def.maxStack = 1;
  def.type = ITEM_TYPE_MATERIAL;
  def.scienceTier = (uint8_t)VOLT_ULV;
  def.onUse = QuestBookUse;
  Item_Register(def);
}

REGISTER_MODULE(MODULE_PRIO_QUEST_CONTENT, Quests_Init);
