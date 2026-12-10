#include "module_init.h"
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#if defined(__GNUC__)
extern const ModuleInitEntry __start_module_inits[] __attribute__((weak));
extern const ModuleInitEntry __stop_module_inits[] __attribute__((weak));
#endif

static int ModuleCompare(const void *a, const void *b) {
  const ModuleInitEntry *ea = (const ModuleInitEntry *)a;
  const ModuleInitEntry *eb = (const ModuleInitEntry *)b;
  if (ea->priority < eb->priority)
    return -1;
  if (ea->priority > eb->priority)
    return 1;
  return 0;
}

void Module_InitPriority(int priority) {
#if defined(__GNUC__)
  if (__start_module_inits == NULL || __stop_module_inits == NULL)
    return;
  ptrdiff_t count = __stop_module_inits - __start_module_inits;
  for (ptrdiff_t i = 0; i < count; i++)
    if (__start_module_inits[i].priority == priority)
      __start_module_inits[i].fn();
#else
  (void)priority;
#endif
}

void Module_InitAll(void) {
#if defined(__GNUC__)
  if (__start_module_inits == NULL || __stop_module_inits == NULL)
    return;
  ptrdiff_t count = __stop_module_inits - __start_module_inits;
  if (count <= 0)
    return;
  ModuleInitEntry *entries =
      (ModuleInitEntry *)malloc((size_t)count * sizeof(*entries));
  if (entries == NULL)
    return;
  memcpy(entries, __start_module_inits, (size_t)count * sizeof(*entries));
  qsort(entries, (size_t)count, sizeof(*entries), ModuleCompare);
  for (ptrdiff_t i = 0; i < count; i++)
    entries[i].fn();
  free(entries);
#endif
}
