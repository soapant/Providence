#pragma once
#include <stdbool.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#include <windows.h>
#else
#include <pthread.h>
#endif

typedef void (*PlatformThreadFunc)(void *arg);

#if defined(_WIN32)
typedef HANDLE PlatformThread;
typedef CRITICAL_SECTION PlatformMutex;
typedef CONDITION_VARIABLE PlatformCond;
#else
typedef pthread_t PlatformThread;
typedef pthread_mutex_t PlatformMutex;
typedef pthread_cond_t PlatformCond;
#endif

void PlatformMutexInit(PlatformMutex *mutex);
void PlatformMutexDestroy(PlatformMutex *mutex);
void PlatformMutexLock(PlatformMutex *mutex);
void PlatformMutexUnlock(PlatformMutex *mutex);

void PlatformCondInit(PlatformCond *cond);
void PlatformCondDestroy(PlatformCond *cond);
void PlatformCondWait(PlatformCond *cond, PlatformMutex *mutex);
void PlatformCondSignal(PlatformCond *cond);

bool PlatformThreadCreate(PlatformThread *thread, PlatformThreadFunc func,
                          void *arg);
void PlatformThreadJoin(PlatformThread thread);

bool Platform_ReplaceFile(const char *src, const char *dst);
