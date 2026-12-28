/* qnx_libc.h: the QNX 6.3 libc functions and constants that CPPlugin.cpp (CPPlugin.so) and libcicplay's
 * cpl_hmi.cpp use, declared by hand: there are no C++ runtime headers for this target. C++ only (an extern "C"
 * block); a file that includes it must not also include the libc headers. cpl_hmi.cpp includes it only under
 * __QNX__ (its host build uses the system headers instead); CPPlugin.cpp always.
 *
 * Declarations and macros only, no storage. The guard keeps the host-test build, where CPPlugin.cpp includes
 * cpl_hmi.cpp into one translation unit, from reading it twice. */
#ifndef QNX_LIBC_H
#define QNX_LIBC_H

extern "C" {
int open(const char*, int, ...);
int write(int, const void*, unsigned int);
int close(int);
int read(int, void*, unsigned int);
int fsync(int);
long lseek(int, long, int);
int unlink(const char*);
int rename(const char*, const char*);
int mkdir(const char*, int);
int access(const char*, int);
struct timespec { long tv_sec; long tv_nsec; };
int clock_gettime(int, struct timespec*);
int nanosleep(const struct timespec*, struct timespec*);
unsigned int sleep(unsigned int);
int pthread_create(int*, const void*, void* (*)(void*), void*);
int pthread_detach(int);
int pthread_join(int, void**);
int pthread_self(void);
int pthread_mutex_init(void*, const void*);
int pthread_mutex_lock(void*);
int pthread_mutex_unlock(void*);
void* dlopen(const char*, int);
void* dlsym(void*, const char*);
int spawnl(int, const char*, const char*, ...);
int waitpid(int, int*, int);
int kill(int, int);
int shm_open(const char*, int, ...);
void* mmap(void*, unsigned int, int, int, int, long);
int munmap(void*, unsigned int);
int devctl(int, int, void*, unsigned int, int*);   /* <devctl.h>: returns 0 (EOK) or an errno value */
int* __get_errno_ptr(void);
}
#define errno (*__get_errno_ptr())
#define ESRCH 3
#define ECHILD 10
#define EINTR 4
#define P_NOWAIT 1
#define WNOHANG 0x0040
#define O_WRONLY 0x0001
#define O_APPEND 0x0008
#define O_CREAT  0x0100
#define O_TRUNC  0x0200
#ifndef RTLD_NOW
#define RTLD_NOW 2
#endif
#ifndef O_RDONLY
#define O_RDONLY 0
#endif
#ifndef SEEK_SET
#define SEEK_SET 0
#endif
#ifndef SEEK_END
#define SEEK_END 2
#endif
#ifndef CLOCK_REALTIME
#define CLOCK_REALTIME 0
#endif
#ifndef MAP_SHARED
#define MAP_SHARED 1
#endif

#endif /* QNX_LIBC_H */
