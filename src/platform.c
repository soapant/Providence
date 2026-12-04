#include "platform.h"
#include <stdio.h>
#include <stdlib.h>

#if defined(_WIN32)
void PlatformMutexInit(PlatformMutex *mutex) {
  InitializeCriticalSection(mutex);
}

void PlatformMutexDestroy(PlatformMutex *mutex) {
  DeleteCriticalSection(mutex);
}

void PlatformMutexLock(PlatformMutex *mutex) { EnterCriticalSection(mutex); }

void PlatformMutexUnlock(PlatformMutex *mutex) { LeaveCriticalSection(mutex); }

void PlatformCondInit(PlatformCond *cond) { InitializeConditionVariable(cond); }

void PlatformCondDestroy(PlatformCond *cond) { (void)cond; }

void PlatformCondWait(PlatformCond *cond, PlatformMutex *mutex) {
  SleepConditionVariableCS(cond, mutex, INFINITE);
}

void PlatformCondSignal(PlatformCond *cond) { WakeConditionVariable(cond); }

typedef struct {
  PlatformThreadFunc func;
  void *arg;
} PlatformThreadThunk;

static DWORD WINAPI PlatformThreadEntry(LPVOID param) {
  PlatformThreadThunk *thunk = (PlatformThreadThunk *)param;
  PlatformThreadFunc func = thunk->func;
  void *arg = thunk->arg;
  free(thunk);
  func(arg);
  return 0;
}

bool PlatformThreadCreate(PlatformThread *thread, PlatformThreadFunc func,
                          void *arg) {
  PlatformThreadThunk *thunk = malloc(sizeof(*thunk));
  if (thunk == NULL)
    return false;
  thunk->func = func;
  thunk->arg = arg;
  *thread = CreateThread(NULL, 0, PlatformThreadEntry, thunk, 0, NULL);
  if (*thread == NULL) {
    free(thunk);
    return false;
  }
  return true;
}

void PlatformThreadJoin(PlatformThread thread) {
  WaitForSingleObject(thread, INFINITE);
  CloseHandle(thread);
}

bool Platform_ReplaceFile(const char *src, const char *dst) {
  return MoveFileExA(src, dst,
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

#else

void PlatformMutexInit(PlatformMutex *mutex) {
  pthread_mutex_init(mutex, NULL);
}

void PlatformMutexDestroy(PlatformMutex *mutex) {
  pthread_mutex_destroy(mutex);
}

void PlatformMutexLock(PlatformMutex *mutex) { pthread_mutex_lock(mutex); }

void PlatformMutexUnlock(PlatformMutex *mutex) { pthread_mutex_unlock(mutex); }

void PlatformCondInit(PlatformCond *cond) { pthread_cond_init(cond, NULL); }

void PlatformCondDestroy(PlatformCond *cond) { pthread_cond_destroy(cond); }

void PlatformCondWait(PlatformCond *cond, PlatformMutex *mutex) {
  pthread_cond_wait(cond, mutex);
}

void PlatformCondSignal(PlatformCond *cond) { pthread_cond_signal(cond); }

typedef struct {
  PlatformThreadFunc func;
  void *arg;
} PlatformThreadThunk;

static void *PlatformThreadEntry(void *param) {
  PlatformThreadThunk *thunk = (PlatformThreadThunk *)param;
  PlatformThreadFunc func = thunk->func;
  void *arg = thunk->arg;
  free(thunk);
  func(arg);
  return NULL;
}

bool PlatformThreadCreate(PlatformThread *thread, PlatformThreadFunc func,
                          void *arg) {
  PlatformThreadThunk *thunk = malloc(sizeof(*thunk));
  if (thunk == NULL)
    return false;
  thunk->func = func;
  thunk->arg = arg;
  if (pthread_create(thread, NULL, PlatformThreadEntry, thunk) != 0) {
    free(thunk);
    return false;
  }
  return true;
}

void PlatformThreadJoin(PlatformThread thread) { pthread_join(thread, NULL); }

bool Platform_ReplaceFile(const char *src, const char *dst) {
  return rename(src, dst) == 0;
}

#endif
