#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "block.h"
#include "colorful.h"
#include "game.h"
#include "items.h"
#include "recipes.h"
#include "registry_cook.h"

static void QueueItem(const char *name, const char *tags) {
  ItemDef def = {0};
  def.name = name;
  def.displayName = name;
  def.icon = "";
  def.maxStack = 64;
  def.type = ITEM_TYPE_MATERIAL;
  def.tags = tags;
  Item_Register(def);
}

static int seenColors;

static void CountColor(const ColorfulColor *color, void *user) {
  (void)user;
  assert(color != NULL && color->id[0] != '\0');
  assert(color->name[0] != '\0');
  assert(color->hex[0] == '#');
  seenColors++;
}

int main(void) {
  SetTraceLogLevel(LOG_NONE);
  SetConfigFlags(FLAG_WINDOW_HIDDEN);
  QueueItem("colorful_test_a", "colorful:testfam,color:white");
  QueueItem("colorful_test_b", "colorful:testfam,color:pink");
  QueueItem("colorful_test_plain", "misc");
  GameState game = {0};
  RegistryCook_Disable();
  Game_Init(&game);
  ItemId a = Item_FromName("colorful_test_a");
  ItemId b = Item_FromName("colorful_test_b");
  ItemId plain = Item_FromName("colorful_test_plain");
  assert(a != ITEM_NONE && b != ITEM_NONE && plain != ITEM_NONE);
  assert(Colorful_ColorCount() >= 2);
  assert(Colorful_ColorIndex("white") >= 0);
  assert(Colorful_ColorIndex("pink") >= 0);
  assert(Colorful_ColorIndex("nonexistent_color") < 0);
  assert(Colorful_CycleVariant(plain, 1) == ITEM_NONE);
  assert(Colorful_CycleVariant(a, 1) == b);
  assert(Colorful_CycleVariant(b, 1) == a);
  assert(Colorful_CycleVariant(a, -1) == b);
  assert(Colorful_CycleVariant(b, -1) == a);
  assert(Item_FindTagPrefix(a, "colorful:") != NULL);
  assert(Item_FindTagPrefix(a, "color:") != NULL);
  assert(Item_FindTagPrefix(plain, "colorful:") == NULL);

  seenColors = 0;
  Colorful_ForEachColorDo(CountColor, NULL);
  assert(seenColors == Colorful_ColorCount());
  const ColorfulColor *first = Colorful_ColorAt(0);
  assert(first != NULL);
  assert(strcmp(first->id, Colorful_ColorId(0)) == 0);
  assert(Colorful_ColorAt(Colorful_ColorCount()) == NULL);

  {
    int colorfulBlocks = 0;
    for (BlockId b = 1; b < Block_Count(); b++) {
      BlockType *bt = Block_GetType(b);
      if (bt == NULL || bt->tags == NULL ||
          strstr(bt->tags, "colorful:") == NULL)
        continue;
      colorfulBlocks++;
      assert(Block_IsDecor(bt));
    }
    assert(colorfulBlocks > 0);
  }

  {
    int errs = Recipes_DefErrorCount();
    Recipes_SetContext("crafting_table", VOLT_ULV);
    Colorful_ForEachColor(VOLT_ULV, "4 %{color_name} Wool -> 1 Cobblestone");
    Colorful_ForEachColor(VOLT_ULV, "4 Cobblestone -> 1 %{color_name} Dye");
    assert(Recipes_DefErrorCount() == errs);
  }

  printf("ok\n");
  return 0;
}
