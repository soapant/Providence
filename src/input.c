#include "input.h"
#include "deps/raylib.h"
#include <stdio.h>
#include <string.h>

typedef struct InputBinding {
  int primary;
  int secondary;
} InputBinding;

static const InputActionDef actionDefs[] = {
    [INPUT_MOD_CTRL] = {"mod.ctrl", "Control", "Modifiers", INPUT_CTX_GLOBAL,
                        KEY_LEFT_CONTROL, KEY_RIGHT_CONTROL},
    [INPUT_MOD_SHIFT] = {"mod.shift", "Shift", "Modifiers", INPUT_CTX_GLOBAL,
                         KEY_LEFT_SHIFT, KEY_RIGHT_SHIFT},
    [INPUT_MOD_ALT] = {"mod.alt", "Alt", "Modifiers", INPUT_CTX_GLOBAL,
                       KEY_LEFT_ALT, KEY_RIGHT_ALT},

    [INPUT_MOVE_FORWARD] = {"move.forward", "Move Forward", "Movement",
                           INPUT_CTX_WORLD, KEY_W, 0},
    [INPUT_MOVE_BACK] = {"move.back", "Move Back", "Movement", INPUT_CTX_WORLD,
                        KEY_S, 0},
    [INPUT_MOVE_LEFT] = {"move.left", "Move Left", "Movement", INPUT_CTX_WORLD,
                        KEY_A, 0},
    [INPUT_MOVE_RIGHT] = {"move.right", "Move Right", "Movement",
                         INPUT_CTX_WORLD, KEY_D, 0},
    [INPUT_JUMP] = {"move.jump", "Jump", "Movement", INPUT_CTX_WORLD, KEY_SPACE,
                   0},
    [INPUT_SNEAK] = {"move.sneak", "Sneak", "Movement", INPUT_CTX_WORLD,
                    KEY_LEFT_CONTROL, 0},
    [INPUT_SPRINT] = {"move.sprint", "Sprint", "Movement", INPUT_CTX_WORLD,
                     KEY_LEFT_SHIFT, 0},

    [INPUT_INVENTORY] = {"world.inventory", "Open Inventory", "World",
                         INPUT_CTX_WORLD, KEY_E, 0},
    [INPUT_PAUSE] = {"world.pause", "Pause", "World",
                    INPUT_CTX_WORLD | INPUT_CTX_PAUSE, KEY_ESCAPE, 0},
    [INPUT_DEBUG_OVERLAY] = {"world.debug", "Debug Overlay", "World",
                            INPUT_CTX_WORLD, KEY_F3, 0},
    [INPUT_DROP] = {"world.drop", "Drop Item", "World",
                    INPUT_CTX_WORLD | INPUT_CTX_INVENTORY, KEY_Q, 0},
    [INPUT_PULL_NEARBY] = {"world.pull", "Pull Nearby Block", "World",
                          INPUT_CTX_WORLD, KEY_C, 0},
    [INPUT_MAP] = {"world.map", "Map", "World", INPUT_CTX_WORLD | INPUT_CTX_MAP,
                  KEY_M, 0},
    [INPUT_PRODUCTION] = {"world.production", "Production View", "World",
                         INPUT_CTX_WORLD | INPUT_CTX_STATS, KEY_P, 0},
    [INPUT_BACKPACK] = {"world.backpack", "Backpack", "World",
                       INPUT_CTX_WORLD | INPUT_CTX_INVENTORY, KEY_B, 0},
    [INPUT_QUESTS] = {"world.quests", "Quest Book", "World",
                     INPUT_CTX_WORLD | INPUT_CTX_INVENTORY, KEY_GRAVE, 0},
    [INPUT_COMMAND] = {"world.command", "Command Console", "World",
                      INPUT_CTX_WORLD, KEY_SLASH, 0},
    [INPUT_HOTBAR_1] = {"hotbar.1", "Hotbar 1", "World", INPUT_CTX_WORLD,
                       KEY_ONE, 0},
    [INPUT_HOTBAR_2] = {"hotbar.2", "Hotbar 2", "World", INPUT_CTX_WORLD,
                       KEY_TWO, 0},
    [INPUT_HOTBAR_3] = {"hotbar.3", "Hotbar 3", "World", INPUT_CTX_WORLD,
                       KEY_THREE, 0},
    [INPUT_HOTBAR_4] = {"hotbar.4", "Hotbar 4", "World", INPUT_CTX_WORLD,
                       KEY_FOUR, 0},
    [INPUT_HOTBAR_5] = {"hotbar.5", "Hotbar 5", "World", INPUT_CTX_WORLD,
                       KEY_FIVE, 0},
    [INPUT_HOTBAR_6] = {"hotbar.6", "Hotbar 6", "World", INPUT_CTX_WORLD,
                       KEY_SIX, 0},
    [INPUT_HOTBAR_7] = {"hotbar.7", "Hotbar 7", "World", INPUT_CTX_WORLD,
                       KEY_SEVEN, 0},
    [INPUT_HOTBAR_8] = {"hotbar.8", "Hotbar 8", "World", INPUT_CTX_WORLD,
                       KEY_EIGHT, 0},
    [INPUT_HOTBAR_9] = {"hotbar.9", "Hotbar 9", "World", INPUT_CTX_WORLD,
                       KEY_NINE, 0},

    [INPUT_CANCEL] = {"ui.cancel", "Cancel / Close", "Inventory & GUI",
                     INPUT_CTX_ALL, KEY_ESCAPE, 0},
    [INPUT_CYCLE_SEARCH] = {"ui.search", "Cycle Search Box", "Inventory & GUI",
                           INPUT_CTX_INVENTORY | INPUT_CTX_GUI, KEY_TAB, 0},
    [INPUT_SELECT_ALL_TEXT] = {"ui.select_all", "Select All Text",
                              "Inventory & GUI", INPUT_CTX_TEXT, KEY_A, 0},
    [INPUT_TEXT_BACKSPACE] = {"ui.backspace", "Delete Text",
                             "Inventory & GUI", INPUT_CTX_TEXT,
                             KEY_BACKSPACE, 0},
    [INPUT_TEXT_SUBMIT] = {"ui.submit", "Submit Text", "Inventory & GUI",
                          INPUT_CTX_TEXT, KEY_ENTER, 0},
    [INPUT_TEXT_SUBMIT_KP] = {"ui.submit_kp", "Submit Text (Keypad)",
                             "Inventory & GUI", INPUT_CTX_TEXT, KEY_KP_ENTER,
                             0},
    [INPUT_LIST_UP] = {"ui.list_up", "List Up", "Inventory & GUI",
                      INPUT_CTX_TEXT | INPUT_CTX_COMMAND, KEY_UP, 0},
    [INPUT_LIST_DOWN] = {"ui.list_down", "List Down", "Inventory & GUI",
                        INPUT_CTX_TEXT | INPUT_CTX_COMMAND, KEY_DOWN, 0},
    [INPUT_COMMAND_COMPLETE] = {"ui.complete", "Complete Command",
                               "Inventory & GUI", INPUT_CTX_COMMAND, KEY_TAB,
                               0},
    [INPUT_SHOW_TAGS] = {"ui.tags", "Show Item Tags", "Inventory & GUI",
                        INPUT_CTX_GUI, KEY_TAB, 0},
    [INPUT_BOOKMARK] = {"ui.bookmark", "Bookmark", "Inventory & GUI",
                       INPUT_CTX_INVENTORY | INPUT_CTX_RECIPE, KEY_A, 0},
    [INPUT_PULL_CHAIN] = {"ui.pull_chain", "Pull / Chain Craft",
                         "Inventory & GUI",
                         INPUT_CTX_INVENTORY | INPUT_CTX_RECIPE, KEY_C, 0},
    [INPUT_PUSH_ITEM] = {"ui.push", "Push Item", "Inventory & GUI",
                        INPUT_CTX_INVENTORY, KEY_P, 0},
    [INPUT_RECIPE] = {"ui.recipe", "Show Recipe", "Inventory & GUI",
                     INPUT_CTX_INVENTORY | INPUT_CTX_RECIPE, KEY_R, 0},
    [INPUT_USES] = {"ui.uses", "Show Uses", "Inventory & GUI",
                   INPUT_CTX_INVENTORY | INPUT_CTX_RECIPE, KEY_U, 0},
    [INPUT_RECIPE_HISTORY_NEXT] = {"ui.history_next", "Recipe History Next",
                                  "Inventory & GUI", INPUT_CTX_RECIPE, KEY_R,
                                  0},
    [INPUT_RECIPE_HISTORY_PREV] = {"ui.history_prev",
                                  "Recipe History Previous", "Inventory & GUI",
                                  INPUT_CTX_RECIPE, KEY_U, 0},
    [INPUT_RECIPE_PULL] = {"ui.recipe_pull", "Pull Recipe Items",
                          "Inventory & GUI", INPUT_CTX_RECIPE, KEY_C, 0},
};

_Static_assert(sizeof(actionDefs) / sizeof(actionDefs[0]) == INPUT_COUNT,
               "input action table must match InputAction");

static InputBinding bindings[INPUT_COUNT];
static bool inputInitialized;

static bool InputValid(InputAction action) {
  return (int)action >= 0 && action < INPUT_COUNT;
}

static void InputInitInternal(void) {
  if (inputInitialized)
    return;
  inputInitialized = true;
  for (int i = 0; i < INPUT_COUNT; i++) {
    bindings[i].primary = actionDefs[i].defaultPrimary;
    bindings[i].secondary = actionDefs[i].defaultSecondary;
  }
}

void Input_Init(void) { InputInitInternal(); }

void Input_DisableExitKey(void) { SetExitKey(KEY_NULL); }

int Input_ActionCount(void) { return INPUT_COUNT; }

const InputActionDef *Input_ActionDefAt(int index) {
  if (index < 0 || index >= INPUT_COUNT)
    return NULL;
  return &actionDefs[index];
}

const InputActionDef *Input_ActionDef(InputAction action) {
  return InputValid(action) ? &actionDefs[action] : NULL;
}

const char *Input_ActionId(InputAction action) {
  return InputValid(action) ? actionDefs[action].id : "";
}

const char *Input_ActionLabel(InputAction action) {
  return InputValid(action) ? actionDefs[action].label : "";
}

const char *Input_ActionCategory(InputAction action) {
  return InputValid(action) ? actionDefs[action].category : "";
}

unsigned Input_ActionContexts(InputAction action) {
  return InputValid(action) ? actionDefs[action].contexts : 0;
}

static bool KeyDown(int key) { return key != 0 && IsKeyDown(key); }

bool Input_ActionPressed(InputAction action) {
  InputInitInternal();
  if (!InputValid(action))
    return false;
  const InputBinding *b = &bindings[action];
  return (b->primary != 0 && IsKeyPressed(b->primary)) ||
         (b->secondary != 0 && IsKeyPressed(b->secondary));
}

bool Input_ActionDown(InputAction action) {
  InputInitInternal();
  if (!InputValid(action))
    return false;
  const InputBinding *b = &bindings[action];
  return KeyDown(b->primary) || KeyDown(b->secondary);
}

bool Input_ActionReleased(InputAction action) {
  InputInitInternal();
  if (!InputValid(action))
    return false;
  const InputBinding *b = &bindings[action];
  return (b->primary != 0 && IsKeyReleased(b->primary)) ||
         (b->secondary != 0 && IsKeyReleased(b->secondary));
}

bool Input_ActionPressedRepeat(InputAction action) {
  InputInitInternal();
  if (!InputValid(action))
    return false;
  const InputBinding *b = &bindings[action];
  return (b->primary != 0 && IsKeyPressedRepeat(b->primary)) ||
         (b->secondary != 0 && IsKeyPressedRepeat(b->secondary));
}

bool Input_ModDown(InputAction modifier) { return Input_ActionDown(modifier); }

int Input_ActionPrimaryKey(InputAction action) {
  InputInitInternal();
  return InputValid(action) ? bindings[action].primary : 0;
}

int Input_ActionSecondaryKey(InputAction action) {
  InputInitInternal();
  return InputValid(action) ? bindings[action].secondary : 0;
}

void Input_SetBinding(InputAction action, int key) {
  Input_SetBindingKeys(action, key, 0);
}

void Input_SetBindingKeys(InputAction action, int primary, int secondary) {
  InputInitInternal();
  if (!InputValid(action))
    return;
  bindings[action].primary = primary;
  bindings[action].secondary = secondary;
}

void Input_ResetBinding(InputAction action) {
  InputInitInternal();
  if (!InputValid(action))
    return;
  bindings[action].primary = actionDefs[action].defaultPrimary;
  bindings[action].secondary = actionDefs[action].defaultSecondary;
}

void Input_ResetDefaults(void) {
  InputInitInternal();
  for (int i = 0; i < INPUT_COUNT; i++) {
    bindings[i].primary = actionDefs[i].defaultPrimary;
    bindings[i].secondary = actionDefs[i].defaultSecondary;
  }
}

int Input_ActionFromId(const char *id) {
  if (id == NULL)
    return -1;
  for (int i = 0; i < INPUT_COUNT; i++)
    if (strcmp(actionDefs[i].id, id) == 0)
      return i;
  return -1;
}

static void InputKeyLabel(int key, char *out, size_t cap) {
  if (out == NULL || cap == 0)
    return;
  if (key == 0) {
    snprintf(out, cap, "Unbound");
    return;
  }
  const char *name = GetKeyName(key);
  snprintf(out, cap, "%s", name != NULL ? name : "?");
  if (out[0] >= 'a' && out[0] <= 'z')
    out[0] = (char)(out[0] - 'a' + 'A');
}

const char *Input_ActionBindingText(InputAction action) {
  InputInitInternal();
  if (!InputValid(action))
    return "";
  char a[64];
  char b[64];
  InputKeyLabel(bindings[action].primary, a, sizeof(a));
  if (bindings[action].secondary == 0)
    return TextFormat("%s", a);
  InputKeyLabel(bindings[action].secondary, b, sizeof(b));
  return TextFormat("%s / %s", a, b);
}
