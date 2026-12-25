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
        unsigned long pid = 0;
        int digits = 0, fits = 1;
        for (; *s >= '0' && *s <= '9'; ++s, ++digits) {
            unsigned long d = (unsigned long)(*s - '0');
            if (pid > (0x7fffffffUL - d) / 10)
                fits = 0;
            else
                pid = pid * 10 + d;
        }
        if (fits && digits && !*s && pid > 1)
            out[n++] = (int)pid;
    }
    closedir(d);
    return n;
}
