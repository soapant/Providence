#include "input.h"
#include "deps/raylib.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

#define INPUT_KEY_SCAN_MAX 512

typedef struct InputBinding {
  int primary;
  int secondary;
} InputBinding;

static const InputActionDef coreDefs[] = {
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

_Static_assert(sizeof(coreDefs) / sizeof(coreDefs[0]) == INPUT_COUNT,
               "input action table must match InputAction");

static InputActionDef dynamicDefs[INPUT_MAX_ACTIONS - INPUT_COUNT];
static int dynamicCount;
static InputBinding bindings[INPUT_MAX_ACTIONS];
static bool inputInitialized;

static const InputActionDef *InputDefAtInternal(int index) {
  if (index < 0)
    return NULL;
  if (index < INPUT_COUNT)
    return &coreDefs[index];
  int dynamic = index - INPUT_COUNT;
  return dynamic < dynamicCount ? &dynamicDefs[dynamic] : NULL;
}

static bool InputValid(InputAction action) {
  return (int)action >= 0 && (int)action < INPUT_COUNT + dynamicCount;
}

static void InputInitInternal(void) {
  if (inputInitialized)
    return;
  inputInitialized = true;
  for (int i = 0; i < INPUT_COUNT; i++) {
    bindings[i].primary = coreDefs[i].defaultPrimary;
    bindings[i].secondary = coreDefs[i].defaultSecondary;
  }
}

void Input_Init(void) { InputInitInternal(); }

void Input_DisableExitKey(void) { SetExitKey(KEY_NULL); }

InputAction Input_RegisterAction(const char *id, const char *label,
                                 const char *category, unsigned contexts,
                                 int defaultPrimary, int defaultSecondary) {
  InputInitInternal();
  if (id == NULL || id[0] == '\0' || label == NULL || category == NULL)
    return INPUT_ACTION_INVALID;
  for (int i = 0; i < INPUT_COUNT + dynamicCount; i++) {
    const InputActionDef *d = InputDefAtInternal(i);
    if (d != NULL && strcmp(d->id, id) == 0)
      return (InputAction)i;
  }
  if (dynamicCount >= INPUT_MAX_ACTIONS - INPUT_COUNT)
    return INPUT_ACTION_INVALID;
  int index = INPUT_COUNT + dynamicCount++;
  dynamicDefs[index - INPUT_COUNT] = (InputActionDef){
      id, label, category, contexts, defaultPrimary, defaultSecondary};
  bindings[index].primary = defaultPrimary;
  bindings[index].secondary = defaultSecondary;
  return (InputAction)index;
}

int Input_KeyFromName(const char *name) {
  if (name == NULL || name[0] == '\0')
    return 0;
  if (name[1] == '\0') {
    unsigned char c = (unsigned char)name[0];
    if (c >= 'a' && c <= 'z')
      c = (unsigned char)(c - 'a' + 'A');
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
      return (int)c;
  }
  for (int key = 1; key < INPUT_KEY_SCAN_MAX; key++) {
    const char *keyName = GetKeyName(key);
    if (keyName != NULL && strcasecmp(keyName, name) == 0)
      return key;
  }
  return 0;
}

int Input_ActionCount(void) {
  InputInitInternal();
  return INPUT_COUNT + dynamicCount;
}

const InputActionDef *Input_ActionDefAt(int index) {
  InputInitInternal();
  return InputDefAtInternal(index);
}

const InputActionDef *Input_ActionDef(InputAction action) {
  InputInitInternal();
  return InputValid(action) ? InputDefAtInternal((int)action) : NULL;
}

const char *Input_ActionId(InputAction action) {
  const InputActionDef *d = Input_ActionDef(action);
  return d != NULL ? d->id : "";
}

const char *Input_ActionLabel(InputAction action) {
  const InputActionDef *d = Input_ActionDef(action);
  return d != NULL ? d->label : "";
}

const char *Input_ActionCategory(InputAction action) {
  const InputActionDef *d = Input_ActionDef(action);
  return d != NULL ? d->category : "";
}

unsigned Input_ActionContexts(InputAction action) {
  const InputActionDef *d = Input_ActionDef(action);
  return d != NULL ? d->contexts : 0;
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
  const InputActionDef *d = InputValid(action) ? InputDefAtInternal((int)action)
                                                : NULL;
  if (d == NULL)
    return;
  bindings[action].primary = d->defaultPrimary;
  bindings[action].secondary = d->defaultSecondary;
}

void Input_ResetDefaults(void) {
  InputInitInternal();
  for (int i = 0; i < INPUT_COUNT + dynamicCount; i++) {
    const InputActionDef *d = InputDefAtInternal(i);
    bindings[i].primary = d->defaultPrimary;
    bindings[i].secondary = d->defaultSecondary;
  }
}

int Input_ActionFromId(const char *id) {
  InputInitInternal();
  if (id == NULL)
    return -1;
  for (int i = 0; i < INPUT_COUNT + dynamicCount; i++) {
    const InputActionDef *d = InputDefAtInternal(i);
    if (d != NULL && strcmp(d->id, id) == 0)
      return i;
  }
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
