#pragma once

typedef void (*ModuleInitFn)(void);

typedef struct ModuleInitEntry {
  int priority;
  ModuleInitFn fn;
} ModuleInitEntry;

#if defined(__GNUC__)
#define MODULE_INIT_SECTION __attribute__((used, section("module_inits")))
#else
#define MODULE_INIT_SECTION
#endif

#define REGISTER_MODULE(priority, fn)                                          \
  MODULE_INIT_SECTION static const ModuleInitEntry module_init_entry_##fn = {  \
      (priority), (fn)}

enum {
  MODULE_PRIO_BLOCK_MANIFEST = 100,
  MODULE_PRIO_MATERIAL_DATA = 110,
  MODULE_PRIO_ITEM_HISTORY = 115,
  MODULE_PRIO_VOLTAGE_DATA = 120,
  MODULE_PRIO_PROVIDENCE_DATA = 125,
  MODULE_PRIO_BUS_CONTENT = 130,
  MODULE_PRIO_CONDUIT_CONTENT = 140,
  MODULE_PRIO_COLOR_CONTENT = 145,
  MODULE_PRIO_CASING_CONTENT = 146,
  MODULE_PRIO_MACHINE_CONTENT = 150,
  MODULE_PRIO_RECIPE_CONTENT = 160,
  MODULE_PRIO_CABLE_CONTENT = 200,
  MODULE_PRIO_BLOCK_REGISTRY = 300,
  MODULE_PRIO_QUEST_CONTENT = 350,
  MODULE_PRIO_ORE_GEN = 400,
};

void Module_InitAll(void);
void Module_InitPriority(int priority);
