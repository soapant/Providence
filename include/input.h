#ifndef INPUT_H
#define INPUT_H

#include <stdbool.h>
#include <stddef.h>

#define INPUT_CTX_WORLD (1u << 0)
#define INPUT_CTX_INVENTORY (1u << 1)
#define INPUT_CTX_RECIPE (1u << 2)
#define INPUT_CTX_TEXT (1u << 3)
#define INPUT_CTX_COMMAND (1u << 4)
#define INPUT_CTX_MAP (1u << 5)
#define INPUT_CTX_STATS (1u << 6)
#define INPUT_CTX_REGION (1u << 7)
#define INPUT_CTX_PAUSE (1u << 8)
#define INPUT_CTX_GUI (1u << 9)
#define INPUT_CTX_GLOBAL (1u << 10)
#define INPUT_CTX_ALL (0xffffffffu)

typedef enum InputAction {
  INPUT_MOD_CTRL = 0,
  INPUT_MOD_SHIFT,
  INPUT_MOD_ALT,

  INPUT_MOVE_FORWARD,
  INPUT_MOVE_BACK,
  INPUT_MOVE_LEFT,
  INPUT_MOVE_RIGHT,
  INPUT_JUMP,
  INPUT_SNEAK,
  INPUT_SPRINT,

  INPUT_INVENTORY,
  INPUT_PAUSE,
  INPUT_DEBUG_OVERLAY,
  INPUT_DEBUG_DETAIL,
  INPUT_DROP,
  INPUT_PULL_NEARBY,
  INPUT_MAP,
  INPUT_PRODUCTION,
  INPUT_COMMAND,
  INPUT_HOTBAR_1,
  INPUT_HOTBAR_2,
  INPUT_HOTBAR_3,
  INPUT_HOTBAR_4,
  INPUT_HOTBAR_5,
  INPUT_HOTBAR_6,
  INPUT_HOTBAR_7,
  INPUT_HOTBAR_8,
  INPUT_HOTBAR_9,

  INPUT_CANCEL,
  INPUT_CYCLE_SEARCH,
  INPUT_SELECT_ALL_TEXT,
  INPUT_TEXT_BACKSPACE,
  INPUT_TEXT_SUBMIT,
  INPUT_TEXT_SUBMIT_KP,
  INPUT_LIST_UP,
  INPUT_LIST_DOWN,
  INPUT_COMMAND_COMPLETE,
  INPUT_SHOW_TAGS,
  INPUT_BOOKMARK,
  INPUT_PULL_CHAIN,
  INPUT_PUSH_ITEM,
  INPUT_RECIPE,
  INPUT_USES,
  INPUT_RECIPE_HISTORY_NEXT,
  INPUT_RECIPE_HISTORY_PREV,
  INPUT_RECIPE_PULL,

  INPUT_COUNT
} InputAction;

#define INPUT_MAX_ACTIONS 128
#define INPUT_ACTION_INVALID ((InputAction) - 1)

typedef struct InputActionDef {
  const char *id;
  const char *label;
  const char *category;
  unsigned contexts;
  int defaultPrimary;
  int defaultSecondary;
} InputActionDef;

void Input_Init(void);
void Input_DisableExitKey(void);
InputAction Input_RegisterAction(const char *id, const char *label,
                                 const char *category, unsigned contexts,
                                 int defaultPrimary, int defaultSecondary);
int Input_KeyFromName(const char *name);
int Input_ActionCount(void);
const InputActionDef *Input_ActionDefAt(int index);
const InputActionDef *Input_ActionDef(InputAction action);
const char *Input_ActionId(InputAction action);
const char *Input_ActionLabel(InputAction action);
const char *Input_ActionCategory(InputAction action);
unsigned Input_ActionContexts(InputAction action);

bool Input_ActionPressed(InputAction action);
bool Input_ActionDown(InputAction action);
bool Input_ActionReleased(InputAction action);
bool Input_ActionPressedRepeat(InputAction action);
bool Input_ModDown(InputAction modifier);

int Input_ActionPrimaryKey(InputAction action);
int Input_ActionSecondaryKey(InputAction action);
void Input_SetBinding(InputAction action, int key);
void Input_SetBindingKeys(InputAction action, int primary, int secondary);
void Input_ResetBinding(InputAction action);
void Input_ResetDefaults(void);
int Input_ActionFromId(const char *id);
const char *Input_ActionBindingText(InputAction action);

#endif
