#include "platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <sys/stat.h>
#if !defined(_WIN32)
#include <sys/resource.h>
#include <unistd.h>
#include <limits.h>
#endif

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

bool Platform_MakeDirectory(const char *path) {
  return CreateDirectoryA(path, NULL) != 0 ||
         GetLastError() == ERROR_ALREADY_EXISTS;
}

bool Platform_FileExists(const char *path) {
  FILE *f = fopen(path, "rb");
  if (!f)
    return false;
  fclose(f);
  return true;
}

void Platform_ChangeDir(const char *path) {
  if (path && path[0] != '\0')
    SetCurrentDirectoryA(path);
}

static bool PlatformDirHasData(const char *dir, const char *marker) {
  char path[4096];
  snprintf(path, sizeof(path), "%s/%s", dir, marker);
  return Platform_FileExists(path);
}

void Platform_ResolveWorkingDir(const char *marker) {
  if (marker == NULL)
    return;
  if (Platform_FileExists(marker))
    return;
  {
    char buf[MAX_PATH];
    DWORD n = GetModuleFileNameA(NULL, buf, sizeof(buf));
    if (n > 0 && n < sizeof(buf)) {
      for (int i = (int)n - 1; i >= 0; i--) {
        if (buf[i] == '\\' || buf[i] == '/') {
          buf[i] = '\0';
          break;
        }
      }
      if (PlatformDirHasData(buf, marker)) {
        SetCurrentDirectoryA(buf);
        return;
      }
    }
  }
}

static uint64_t Platform_QpcFrequency(void) {
  static uint64_t freq = 0;
  if (freq == 0) {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    freq = (uint64_t)f.QuadPart;
  }
  return freq;
}

uint64_t Platform_NowMicros(void) {
  LARGE_INTEGER c;
  QueryPerformanceCounter(&c);
  return (uint64_t)((double)c.QuadPart * 1000000.0 /
                    (double)Platform_QpcFrequency());
}

uint64_t Platform_NowNanos(void) {
  LARGE_INTEGER c;
  QueryPerformanceCounter(&c);
  return (uint64_t)((double)c.QuadPart * 1000000000.0 /
                    (double)Platform_QpcFrequency());
}

void Platform_Sleep(int seconds) { Sleep(seconds); }

#else
#include <unistd.h>

void PlatformMutexInit(PlatformMutex *mutex) {
  pthread_mutex_init(mutex, NULL);
}

void Platform_Sleep(int seconds) { usleep(seconds * 1000); }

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

bool Platform_MakeDirectory(const char *path) {
  return mkdir(path, 0755) == 0 || errno == EEXIST;
}

bool Platform_FileExists(const char *path) {
  FILE *f = fopen(path, "rb");
  if (!f)
    return false;
  fclose(f);
  return true;
}

void Platform_ChangeDir(const char *path) {
  if (path && path[0] != '\0')
    chdir(path);
}

static bool PlatformDirHasData(const char *dir, const char *marker) {
  char path[4096];
  snprintf(path, sizeof(path), "%s/%s", dir, marker);
  return Platform_FileExists(path);
}

void Platform_ResolveWorkingDir(const char *marker) {
  if (marker == NULL)
    return;
  if (Platform_FileExists(marker))
    return;
  {
    char buf[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n > 0) {
      buf[n] = '\0';
      for (ssize_t i = n - 1; i >= 0; i--) {
        if (buf[i] == '/') {
          buf[i] = '\0';
          break;
        }
      }
      if (PlatformDirHasData(buf, marker)) {
        chdir(buf);
        return;
      }
    }
  }
}

uint64_t Platform_NowMicros(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)ts.tv_nsec / 1000ULL;
}

uint64_t Platform_NowNanos(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

#endif

bool Platform_ProfileEnabled(void) {
  static int enabled = -1;
  if (enabled < 0) {
    const char *value = getenv("PROVIDENCE_PROFILE");
    enabled = (value != NULL && strcmp(value, "0") == 0) ? 0 : 1;
  }
  return enabled != 0;
}

void Platform_ProfileLog(const char *label, uint64_t startMicros) {
  if (!Platform_ProfileEnabled())
    return;
  uint64_t elapsed = Platform_NowMicros() - startMicros;
  fprintf(stderr, "[profile] %-24s %9.3f ms\n", label,
          (double)elapsed / 1000.0);
}

uint64_t Platform_ProcessCpuMicros(void) {
#if defined(_WIN32)
  FILETIME creation, exit, kernel, user;
  if (!GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user))
    return 0;
  ULARGE_INTEGER k, u;
  k.LowPart = kernel.dwLowDateTime;
  k.HighPart = kernel.dwHighDateTime;
  u.LowPart = user.dwLowDateTime;
  u.HighPart = user.dwHighDateTime;
  return (k.QuadPart + u.QuadPart) / 10ull;
#else
  struct rusage usage;
  if (getrusage(RUSAGE_SELF, &usage) != 0)
    return 0;
  uint64_t user = (uint64_t)usage.ru_utime.tv_sec * 1000000ull +
                  (uint64_t)usage.ru_utime.tv_usec;
  uint64_t sys = (uint64_t)usage.ru_stime.tv_sec * 1000000ull +
                 (uint64_t)usage.ru_stime.tv_usec;
  return user + sys;
#endif
}
