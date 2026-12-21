/* The processes /proc lists (proc_pids.c), for code that has no <dirent.h>: cpl_hmi.cpp declares the C library by
 * hand on QNX. */
#ifndef CPL_PROC_PIDS_H
#define CPL_PROC_PIDS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Up to max pids above 1 into out, in /proc's order. Returns how many, or -1 if /proc cannot be read. A QNX pid is
 * not small: the slot's generation is in its upper bits (4099, 8196, ...). */
int cp_proc_pids(int *out, int max);

#ifdef __cplusplus
}
#endif

#endif
