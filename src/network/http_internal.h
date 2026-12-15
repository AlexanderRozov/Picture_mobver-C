#ifndef PMV_HTTP_INTERNAL_H
#define PMV_HTTP_INTERNAL_H

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
typedef CRITICAL_SECTION pmv_mutex;
static int pmv_mutex_init(pmv_mutex *mutex)
{
    return InitializeCriticalSectionAndSpinCount(mutex, 4000U) != 0;
}
static void pmv_mutex_destroy(pmv_mutex *mutex) { DeleteCriticalSection(mutex); }
static void pmv_mutex_lock(pmv_mutex *mutex) { EnterCriticalSection(mutex); }
static void pmv_mutex_unlock(pmv_mutex *mutex) { LeaveCriticalSection(mutex); }
#else
#include <pthread.h>
typedef pthread_mutex_t pmv_mutex;
static int pmv_mutex_init(pmv_mutex *mutex) { return pthread_mutex_init(mutex, NULL) == 0; }
static void pmv_mutex_destroy(pmv_mutex *mutex) { (void)pthread_mutex_destroy(mutex); }
static void pmv_mutex_lock(pmv_mutex *mutex) { (void)pthread_mutex_lock(mutex); }
static void pmv_mutex_unlock(pmv_mutex *mutex) { (void)pthread_mutex_unlock(mutex); }
#endif

#endif
