/* proc_pids.c: the processes /proc lists. See proc_pids.h. */
#include "proc_pids.h"

#include <dirent.h>
#include <stddef.h>

int cp_proc_pids(int *out, int max)
{
    DIR *d = opendir("/proc");
    struct dirent *e;
    int n = 0;
    if (!d)
        return -1;
    while (n < max && (e = readdir(d)) != NULL) {
        const char *s = e->d_name;
        int pid = 0, digits = 0;
        for (; *s >= '0' && *s <= '9' && digits < 9; ++s, ++digits)
            pid = pid * 10 + (*s - '0');
        if (digits && !*s && pid > 1)
            out[n++] = pid;
    }
    closedir(d);
    return n;
}
