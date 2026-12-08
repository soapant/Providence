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

void Module_InitAll(void);
