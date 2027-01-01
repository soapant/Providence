#include "inv_internal.h"

static bool RecipeView_FillMachine(GameState *game, const Recipe *r, bool all,
                                   char *missing, size_t missingCap) {
  if (game == NULL || r == NULL)
    return false;
  if (missing != NULL && missingCap > 0)
    missing[0] = '\0';
  int bx = game->guiBlockX, by = game->guiBlockY, bz = game->guiBlockZ;
  BlockId bid = (BlockId)World_GetBlock(&game->world, bx, by, bz);
  const MachineDef *m = bid != BLOCK_AIR ? Block_GetMachineDef(bid) : NULL;
  bool isCrafting = strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) == 0;
  bool useCraftGrid = isCrafting;
  if (!useCraftGrid && m == NULL)
    return false;
  if (!isCrafting) {
    const char *rid =
        m->recipeId != NULL && m->recipeId[0] != '\0' ? m->recipeId : m->id;
    if (strcmp(rid, r->machine) != 0)
      return false;
  }

  uint64_t craftRuns = 1;
  if (all) {
    craftRuns = UINT64_MAX;
    for (int i = 0; i < r->inputCount; i++) {
      const Ingredient *ing = &r->inputs[i];
      if (ing->amount == 0 || ing->kind == INGREDIENT_FLUID)
        continue;
      if (r->inputNonconsumable != NULL && r->inputNonconsumable[i])
        continue;
      bool duplicate = false;
      uint64_t perRun = 0;
      for (int j = 0; j < r->inputCount; j++) {
        const Ingredient *other = &r->inputs[j];
        if (other->amount == 0 || other->kind == INGREDIENT_FLUID)
          continue;
        if (r->inputNonconsumable != NULL && r->inputNonconsumable[j])
          continue;
        if (!RecipeView_SameIngredient(ing, other))
          continue;
        if (j < i)
          duplicate = true;
        perRun += other->amount;
      }
      if (duplicate || perRun == 0)
        continue;
      U128 have = RecipeView_InvCountIngredient(game, ing);
      uint64_t can = U128_ToU64(have / (U128)perRun);
      if (can < craftRuns)
        craftRuns = can;
    }
    if (craftRuns == UINT64_MAX)
      craftRuns = 1;
    if (craftRuns == 0)
      craftRuns = 1;
  }

  ItemCapability mic = {0};
  FluidCapability mfc = {0};
  if (!useCraftGrid && m != NULL) {
    World_GetItemCapability(&game->world, bx, by, bz, &mic);
    World_GetFluidCapability(&game->world, bx, by, bz, &mfc);
    if (m->slotCount > 0)
      ItemCap_Ensure(&mic, m->slotCount);
    if (m->fluidTankCount > 0)
      FluidCap_Ensure(&mfc, m->fluidTankCount);
  }

  if (!useCraftGrid && m != NULL) {
    for (int si = 0; si < m->slotCount; si++) {
      if (m->slots[si].role == MACHINE_SLOT_OUTPUT ||
          m->slots[si].role == MACHINE_SLOT_AUX)
        continue;
      ItemStack cur = {0};
      ItemCap_Get(&mic, si, &cur);
      if (cur.count == 0 || cur.id == ITEM_NONE)
        continue;
      ItemStack rest = cur;
      InvTransferInto(game->mainInv, INV_SLOTS, &rest);
      ItemCap_Set(&mic, si, rest);
    }
  }

  if (useCraftGrid) {
    for (int i = 0; i < 9; i++) {
      ItemStack *cell = &game->craftInv[i];
      if (cell->count == 0 || cell->id == ITEM_NONE)
        continue;
      ItemStack rest = *cell;
      InvTransferInto(game->mainInv, INV_SLOTS, &rest);
      *cell = rest;
    }
  }

  char missBuf[512];
  size_t missLen = 0;
  missBuf[0] = '\0';
  bool anyMissing = false;
  int slotCursor = 0;
  int tankCursor = 0;
  for (int i = 0; i < r->inputCount; i++) {
    const Ingredient *ing = &r->inputs[i];
    if (ing->amount == 0)
      continue;
    if (ing->kind == INGREDIENT_FLUID) {
      if (useCraftGrid) {
        anyMissing = true;
        const char *fname =
            Fluid_Get(ing->fluid) != NULL ? Fluid_Get(ing->fluid)->name : "?";
        int n = snprintf(missBuf + missLen, sizeof(missBuf) - missLen,
                         "%s%s %llumB", missLen ? "\n" : "", fname,
                         (unsigned long long)(ing->amount * craftRuns));
        if (n > 0 && missLen + (size_t)n < sizeof(missBuf))
          missLen += (size_t)n;
        continue;
      }
      if (m->fluidTankCount <= 0)
        continue;
      int tank = -1;
      for (int t = 0; t < m->fluidTankCount; t++)
        if (m->fluidTanks[t].input) {
          tank = t;
          break;
        }
      if (tankCursor > 0)
        tank = tankCursor < m->fluidTankCount ? tankCursor : -1;
      if (tank < 0)
        continue;
      FluidStack cur = {0, 0};
      U128 cap = 0;
      FluidCap_Get(&mfc, tank, &cur, &cap);
      uint64_t need = ing->amount * craftRuns;
      uint64_t existing = cur.id == ing->fluid ? cur.amount : 0;
      if (existing > need)
        existing = need;
      uint64_t room = cap > cur.amount ? (uint64_t)(cap - cur.amount) : 0;
      uint64_t wantNeed = need - existing;
      uint64_t want = wantNeed < room ? wantNeed : room;
      if (cur.id != 0 && cur.id != ing->fluid)
        want = 0;
      uint64_t added = 0;
      if (want > 0) {
        uint64_t remaining = want;
        for (int k = 0; k < INV_SLOTS + 10 && remaining > 0; k++) {
          ItemStack *src = k < INV_SLOTS ? &game->mainInv[k]
                                         : (k < INV_SLOTS + 9
                                                ? &game->craftInv[k - INV_SLOTS]
                                                : &game->cursorStack);
          if (src->count == 0 || src->fluid.id != ing->fluid ||
              src->fluid.amount == 0)
            continue;
          Item *srcItem = Item_Get(src->id);
          if (srcItem == NULL || srcItem->fluidCapacity == 0)
            continue;
          uint64_t take =
              src->fluid.amount < remaining ? src->fluid.amount : remaining;
          src->fluid.amount -= (uint32_t)take;
          if (src->fluid.amount == 0) {
            src->fluid.id = FLUID_NONE;
          }
          FluidCap_Add(&mfc, tank, ing->fluid, (uint32_t)take);
          added += take;
          remaining -= take;
        }
      }
      tankCursor++;
      if (added + existing < need) {
        anyMissing = true;
        const char *fname =
            Fluid_Get(ing->fluid) != NULL ? Fluid_Get(ing->fluid)->name : "?";
        int n = snprintf(missBuf + missLen, sizeof(missBuf) - missLen,
                         "%s%s %llumB", missLen ? "\n" : "", fname,
                         (unsigned long long)(need - existing - added));
        if (n > 0 && missLen + (size_t)n < sizeof(missBuf))
          missLen += (size_t)n;
      }
      continue;
    }
    ItemStack want = {0};
    Ingredient_ToStack(ing, &want);
    if (want.id == ITEM_NONE || want.count == 0)
      continue;
    bool isTag = ing->kind == INGREDIENT_TAG;
    int slot = -1;
    if (isCrafting) {
      slot = i < 9 ? i : -1;
    } else {
      for (int si = slotCursor; si < m->slotCount; si++) {
        if (m->slots[si].role == MACHINE_SLOT_OUTPUT ||
            m->slots[si].role == MACHINE_SLOT_AUX)
          continue;
        bool accepts = Machine_SlotAccept(m, si, want.id, want.count);
        if (!accepts && isTag && m->slots[si].acceptTag != NULL) {
          for (int t = 0; t < ing->tagCount && !accepts; t++)
            accepts = strcmp(ing->tags[t], m->slots[si].acceptTag) == 0;
        }
        if (accepts) {
          slot = si;
          slotCursor = si + 1;
          break;
        }
      }
    }
    if (slot < 0)
      continue;
    ItemId wantId = want.id;
    if (isTag) {
      ItemId found =
          RecipeView_FirstInvMatch(game, ing, useCraftGrid ? slot : -1);
      if (found != ITEM_NONE)
        wantId = found;
    }
    ItemStack dst = {0};
    if (useCraftGrid)
      dst = game->craftInv[slot];
    else
      ItemCap_Get(&mic, slot, &dst);
    uint64_t maxs = (uint64_t)ItemStack_Max(wantId);
    U128 room = 0;
    if (dst.count == 0)
      room = maxs;
    else if (Ingredient_MatchesItem(ing, dst.id) && dst.fluid.id == 0)
      room = dst.count < maxs ? (U128)maxs - dst.count : 0;
    bool noncons = r->inputNonconsumable != NULL && r->inputNonconsumable[i];
    U128 need = noncons ? want.count : want.count * (U128)craftRuns;
    U128 alreadyThere = 0;
    if (dst.count > 0 && Ingredient_MatchesItem(ing, dst.id) &&
        dst.fluid.id == 0)
      alreadyThere = dst.count < need ? dst.count : need;
    U128 move = need - alreadyThere;
    if (move > room)
      move = room;
    U128 have = RecipeView_InvCountIngredient(game, ing);
    if (useCraftGrid && Ingredient_MatchesItem(ing, dst.id) && dst.count > 0 &&
        have >= dst.count)
      have -= dst.count;
    if (have < move)
      move = have;
    U128 moveTarget = alreadyThere + move;
    U128 moved = alreadyThere;
    for (U128 done = 0; done < move && moved < moveTarget;) {
      bool progress = false;
      for (int k = 0; k < INV_SLOTS + 9 && moved < moveTarget; k++) {
        ItemStack *src =
            k < INV_SLOTS ? &game->mainInv[k] : &game->craftInv[k - INV_SLOTS];
        if (useCraftGrid && src == &game->craftInv[slot])
          continue;
        if (!Ingredient_MatchesItem(ing, src->id) || src->count == 0)
          continue;
        U128 take = src->count < (moveTarget - moved) ? src->count
                                                      : (moveTarget - moved);
        src->count -= take;
        ItemStack ns = dst;
        if (ns.count == 0) {
          ns.id = src->id;
          ns.fluid.id = 0;
          ns.fluid.amount = 0;
          ns.durability = src->durability;
        }
        ns.count += take;
        if (useCraftGrid)
          game->craftInv[slot] = ns;
        else
          ItemCap_Set(&mic, slot, ns);
        dst = ns;
        moved += take;
        progress = true;
      }
      if (Ingredient_MatchesItem(ing, game->cursorStack.id) &&
          game->cursorStack.count > 0 && moved < moveTarget) {
        U128 take = game->cursorStack.count < (moveTarget - moved)
                        ? game->cursorStack.count
                        : (moveTarget - moved);
        game->cursorStack.count -= take;
        ItemStack ns = dst;
        if (ns.count == 0) {
          ns.id = game->cursorStack.id;
          ns.fluid.id = 0;
          ns.fluid.amount = 0;
          ns.durability = game->cursorStack.durability;
        }
        ns.count += take;
        if (useCraftGrid)
          game->craftInv[slot] = ns;
        else
          ItemCap_Set(&mic, slot, ns);
        dst = ns;
        moved += take;
        progress = true;
      }
      if (!progress)
        break;
    }
    if (moved < need) {
      anyMissing = true;
      const char *iname =
          isTag && ing->tagCount > 0
              ? ing->tags[0]
              : (Item_Get(want.id) != NULL ? Item_Get(want.id)->name : "?");
      char missing[48];
      U128_Format(missing, sizeof(missing), need - moved);
      int n = snprintf(missBuf + missLen, sizeof(missBuf) - missLen, "%s%s x%s",
                       missLen ? ", " : "", iname, missing);
      if (n > 0 && missLen + (size_t)n < sizeof(missBuf))
        missLen += (size_t)n;
    }
  }

  if (anyMissing && missing != NULL) {
    if (missingCap > 0)
      snprintf(missing, missingCap, "Missing:\n%s", missBuf);
    return false;
  }
  return true;
}

bool RecipeView_CanFill(GameState *game, const Recipe *r, char *missing,
                        size_t missingCap) {
  if (missing != NULL && missingCap > 0)
    missing[0] = '\0';
  if (game == NULL || r == NULL)
    return false;
  int bx = game->guiBlockX, by = game->guiBlockY, bz = game->guiBlockZ;
  BlockId bid = (BlockId)World_GetBlock(&game->world, bx, by, bz);
  const MachineDef *m = bid != BLOCK_AIR ? Block_GetMachineDef(bid) : NULL;
  bool isCrafting = strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) == 0;
  if (!isCrafting && m == NULL)
    return false;
  if (!isCrafting) {
    const char *rid =
        m->recipeId != NULL && m->recipeId[0] != '\0' ? m->recipeId : m->id;
    if (strcmp(rid, r->machine) != 0)
      return false;
  }

  char missBuf[512];
  size_t missLen = 0;
  missBuf[0] = '\0';
  bool anyMissing = false;
  for (int i = 0; i < r->inputCount; i++) {
    const Ingredient *ing = &r->inputs[i];
    if (ing->amount == 0)
      continue;
    if (ing->kind == INGREDIENT_FLUID) {
      uint64_t have = 0;
      for (int k = 0; k < INV_SLOTS + 10; k++) {
        ItemStack *src =
            k < INV_SLOTS ? &game->mainInv[k]
                          : (k < INV_SLOTS + 9 ? &game->craftInv[k - INV_SLOTS]
                                               : &game->cursorStack);
        if (src->count == 0 || src->fluid.id != ing->fluid ||
            src->fluid.amount == 0)
          continue;
        Item *srcItem = Item_Get(src->id);
        if (srcItem == NULL || srcItem->fluidCapacity == 0)
          continue;
        have += src->fluid.amount;
      }
      if (!isCrafting && m != NULL) {
        FluidCapability fc = {&game->world, bx, by, bz, m->fluidTankCount};
        for (int t = 0; t < m->fluidTankCount; t++) {
          if (!m->fluidTanks[t].input)
            continue;
          FluidStack cur = {0};
          U128 cap = 0;
          if (FluidCap_Get(&fc, t, &cur, &cap) && cur.id == ing->fluid)
            have += cur.amount;
        }
      }
      uint64_t need = ing->amount;
      if (have < need) {
        anyMissing = true;
        const char *fname =
            Fluid_Get(ing->fluid) != NULL ? Fluid_Get(ing->fluid)->name : "?";
        int n = snprintf(missBuf + missLen, sizeof(missBuf) - missLen,
                         "%s%s %llumB", missLen ? "\n" : "", fname,
                         (unsigned long long)(need - have));
        if (n > 0 && missLen + (size_t)n < sizeof(missBuf))
          missLen += (size_t)n;
      }
      continue;
    }
    ItemStack want = {0};
    Ingredient_ToStack(ing, &want);
    if (want.id == ITEM_NONE || want.count == 0)
      continue;
    bool duplicate = false;
    uint64_t groupNeed = 0;
    for (int j = 0; j < r->inputCount; j++) {
      const Ingredient *other = &r->inputs[j];
      if (other->amount == 0 || other->kind == INGREDIENT_FLUID)
        continue;
      if (!RecipeView_SameIngredient(ing, other))
        continue;
      if (j < i)
        duplicate = true;
      groupNeed += other->amount;
    }
    if (duplicate || groupNeed == 0)
      continue;
    U128 have = RecipeView_InvCountIngredient(game, ing);
    if (!isCrafting && m != NULL) {
      for (int si = 0; si < m->slotCount; si++) {
        if (m->slots[si].role == MACHINE_SLOT_OUTPUT ||
            m->slots[si].role == MACHINE_SLOT_AUX)
          continue;
        ItemStack cur = {0};
        if (World_BlockStateGetSlot(&game->world, bx, by, bz, si, &cur) &&
            cur.count > 0 && cur.fluid.id == 0 &&
            Ingredient_MatchesItem(ing, cur.id))
          have += cur.count;
      }
    }
    if (have < groupNeed) {
      anyMissing = true;
      const char *iname =
          ing->kind == INGREDIENT_TAG && ing->tagCount > 0
              ? ing->tags[0]
              : (Item_Get(want.id) != NULL ? Item_Get(want.id)->name : "?");
      char missing[48];
      U128_Format(missing, sizeof(missing), (U128)groupNeed - have);
      int n = snprintf(missBuf + missLen, sizeof(missBuf) - missLen, "%s%s x%s",
                       missLen ? "\n" : "", iname, missing);
      if (n > 0 && missLen + (size_t)n < sizeof(missBuf))
        missLen += (size_t)n;
    }
  }
  if (anyMissing && missing != NULL && missingCap > 0)
    snprintf(missing, missingCap, "Missing:\n%s", missBuf);
  return !anyMissing;
}

bool RecipeView_FillBack(GameState *game, const Recipe *r, bool all,
                         char *missing, size_t missingCap) {
  if (game == NULL || r == NULL)
    return false;
  int bx = game->guiBlockX, by = game->guiBlockY, bz = game->guiBlockZ;
  BlockId bid = (BlockId)World_GetBlock(&game->world, bx, by, bz);
  const MachineDef *m = bid != BLOCK_AIR ? Block_GetMachineDef(bid) : NULL;
  bool isCrafting = strcasecmp(r->machine, RECIPE_MACHINE_CRAFTING_TABLE) == 0;
  if (!isCrafting && m == NULL)
    return false;
  if (!isCrafting && strcmp(r->machine, m->id) != 0 &&
      (m->recipeId == NULL || strcmp(m->recipeId, r->machine) != 0))
    return false;
  ItemStack saveInv[INV_SLOTS], saveCraft[9], saveCursor = game->cursorStack;
  memcpy(saveInv, game->mainInv, sizeof(saveInv));
  memcpy(saveCraft, game->craftInv, sizeof(saveCraft));
  ItemStack saveSlots[128];
  FluidStack saveTanks[BLOCK_FLUID_TANKS_MAX];
  U128 saveTankCaps[BLOCK_FLUID_TANKS_MAX];
  int saveSlotCount = 0;
  int saveTankCount = 0;
  memset(saveSlots, 0, sizeof(saveSlots));
  memset(saveTanks, 0, sizeof(saveTanks));
  memset(saveTankCaps, 0, sizeof(saveTankCaps));
  ItemCapability mic = {0};
  FluidCapability mfc = {0};
  if (m != NULL) {
    World_GetItemCapability(&game->world, bx, by, bz, &mic);
    World_GetFluidCapability(&game->world, bx, by, bz, &mfc);
    saveSlotCount = m->slotCount < 128 ? m->slotCount : 128;
    for (int si = 0; si < saveSlotCount; si++)
      ItemCap_Get(&mic, si, &saveSlots[si]);
    saveTankCount = m->fluidTankCount < BLOCK_FLUID_TANKS_MAX
                        ? m->fluidTankCount
                        : BLOCK_FLUID_TANKS_MAX;
    for (int t = 0; t < saveTankCount; t++)
      FluidCap_Get(&mfc, t, &saveTanks[t], &saveTankCaps[t]);
  }
  bool ok = RecipeView_FillMachine(game, r, all, missing, missingCap);
  if (!ok) {
    memcpy(game->mainInv, saveInv, sizeof(saveInv));
    memcpy(game->craftInv, saveCraft, sizeof(saveCraft));
    game->cursorStack = saveCursor;
    if (m != NULL) {
      for (int si = 0; si < saveSlotCount; si++)
        ItemCap_Set(&mic, si, saveSlots[si]);
      for (int t = 0; t < saveTankCount; t++)
        FluidCap_Set(&mfc, t, saveTanks[t].id, saveTanks[t].amount,
                     saveTankCaps[t]);
    }
    return false;
  }
  game->recipeView.open = false;
  if (m != NULL && game->guiOpen)
    Gui_OpenMachine(game, &game->world, bx, by, bz, m);
  return true;
}
