/* The CIC's telnet over the CarPlay Wi-Fi: cp_telnet.h. */
#include "cp_telnet.h"

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/poll.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>

#include "airplay/ap_net.h"
#include "cic/cpl_paths.h"
#include "cp_log.h"

#define TAG "telnet"

#ifndef PORT                   /* the host test has its own */
#define PORT 23                /* on our Wi-Fi address, as on the CIC's Ethernet */
#endif
#ifndef CIC_PORT
#define CIC_PORT 23            /* the CIC's telnet server, on its own stack */
#endif
#ifndef CIC_ADDR
#define CIC_ADDR INADDR_LOOPBACK
#endif
#ifndef CP_TELNET_SWITCH
#define CP_TELNET_SWITCH CPL_TELNET_ON
#endif
#define PRIO 8                 /* below HmiMain's executor (9) and everything that carries sound or picture */
#define TICK_MS 200            /* how soon a pump notices the end */
#define SEND_MS 2000           /* a side that takes nothing for this long ends the connection */
#define CONNECT_MS 2000        /* the CIC's telnet server answers by then, or the phone is told it does not */
#define CHUNK 1024

/* QNX's socket library, loaded for this alone and kept to itself (RTLD_LOCAL): libcicplay links none, so that no
 * name of it can meet lwIP's, and read / write / close on its sockets are the C library's. */
#ifndef CP_TELNET_LIBSOCKET
#define CP_TELNET_LIBSOCKET "libsocket.so.2"
#endif
typedef int (*socket_fn)(int, int, int);
typedef int (*connect_fn)(int, const struct sockaddr *, socklen_t);
typedef int (*shutdown_fn)(int, int);
typedef int (*setsockopt_fn)(int, int, int, const void *, socklen_t);
typedef int (*getsockopt_fn)(int, int, int, void *, socklen_t *);

/* Loaded once and kept, as voice_qnx.c keeps its libraries: unloading it after a session could leave anything of
 * it that HmiMain or the C library holds pointing at nothing. */
static struct {
    void *lib;
    socket_fn socket;
    connect_fn connect;
    shutdown_fn shutdown;
    setsockopt_fn setsockopt;
    getsockopt_fn getsockopt;
} g_so;
static pthread_once_t g_so_once = PTHREAD_ONCE_INIT;
static void so_load(void)
{
    void *lib = dlopen(CP_TELNET_LIBSOCKET, RTLD_NOW | RTLD_LOCAL);
    if (!lib)
        return;
    g_so.socket = (socket_fn)dlsym(lib, "socket");
    g_so.connect = (connect_fn)dlsym(lib, "connect");
    g_so.shutdown = (shutdown_fn)dlsym(lib, "shutdown");
    g_so.setsockopt = (setsockopt_fn)dlsym(lib, "setsockopt");
    g_so.getsockopt = (getsockopt_fn)dlsym(lib, "getsockopt");
    g_so.lib = lib;
}

struct cp_telnet {
    volatile int stop;
    int listen_fd;
    pthread_t tid;
    /* The one connection: both pumps and the accept thread read these; only the accept thread starts and ends it. */
    int wfd, cfd;              /* the phone's (lwIP) and the CIC telnet server's (QNX) */
    volatile int down;         /* a pump ended: the other is told, and the accept thread ends the connection */
    pthread_t to_cic, to_phone;
    int pumps;                 /* pump threads to join */
    unsigned long up_bytes, down_bytes;
};

/* A write to the CIC's telnet server after it closed (an exit in the shell) raises SIGPIPE, sent to the process
 * (QNX 6.3's write() and send() documentation; it has no MSG_NOSIGNAL). HmiMain ignores SIGPIPE from the start
 * (main() calls signal(SIGPIPE, SIG_IGN), read in B1107-501-1123S; a password read on a terminal, FUN_08ef5ed8, puts a
 * handler that only notes the signal in its place for a moment), so the write fails with EPIPE and the connection
 * ends. Every thread of this file also blocks it, in case a build does not ignore it. */
static void thread_setup(void)
{
    sigset_t s;
    sigemptyset(&s);
    sigaddset(&s, SIGPIPE);
    pthread_sigmask(SIG_BLOCK, &s, NULL);

    struct sched_param sp;
    int policy;
    memset(&sp, 0, sizeof(sp));
    if (pthread_getschedparam(pthread_self(), &policy, &sp) == 0) {
        sp.sched_priority = PRIO;
        pthread_setschedparam(pthread_self(), policy, &sp);
    }
}

/* One side is done: both are told, so the other pump wakes at once. */
static void session_down(struct cp_telnet *t)
{
    t->down = 1;
    ap_net_shutdown(t->wfd);
    g_so.shutdown(t->cfd, SHUT_RDWR);
}

/* Phone -> CIC. */
static void *pump_to_cic(void *arg)
{
    struct cp_telnet *t = arg;
    unsigned char b[CHUNK];
    thread_setup();
    while (!t->stop && !t->down) {
        int n = ap_net_recv(t->wfd, b, sizeof(b), TICK_MS);
        if (n == AP_NET_TIMEOUT)
            continue;
        if (n < 0)
            break;
        int at = 0;
        while (at < n) {
            ssize_t w = write(t->cfd, b + at, (size_t)(n - at));
            if (w > 0) {
                at += (int)w;
                continue;
            }
            if (w < 0 && errno == EINTR)
                continue;
            at = -1;           /* the CIC side failed or did not take it within SEND_MS */
            break;
        }
        if (at < 0)
            break;
        t->up_bytes += (unsigned long)n;
    }
    session_down(t);
    return NULL;
}

/* CIC -> phone. */
static void *pump_to_phone(void *arg)
{
    struct cp_telnet *t = arg;
    unsigned char b[CHUNK];
    thread_setup();
    while (!t->stop && !t->down) {
        ssize_t n = read(t->cfd, b, sizeof(b));
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
            continue;          /* TICK_MS without anything (SO_RCVTIMEO) */
        if (n <= 0)
            break;
        if (ap_net_send_all(t->wfd, b, (size_t)n) != 0)
            break;
        t->down_bytes += (unsigned long)n;
    }
    session_down(t);
    return NULL;
}

/* The CIC's telnet server on its own stack, or -1 with errno set. Never longer than CONNECT_MS: a server that listens
 * but does not answer would otherwise hold the accept thread, and cp_telnet_stop with it, for the stack's SYN retries. */
static int cic_connect(struct cp_telnet *t)
{
    int fd = g_so.socket(AF_INET, SOCK_STREAM, 0), e = 0;
    if (fd < 0)
        return -1;
    struct sockaddr_in a;
    memset(&a, 0, sizeof(a));
#ifdef __QNXNTO__
    a.sin_len = sizeof(a);
#endif
    a.sin_family = AF_INET;
    a.sin_port = htons(CIC_PORT);
    a.sin_addr.s_addr = htonl(CIC_ADDR);
    int fl = fcntl(fd, F_GETFL, 0);
    if (fl < 0 || fcntl(fd, F_SETFL, fl | O_NONBLOCK) != 0)
        e = errno;
    else if (g_so.connect(fd, (const struct sockaddr *)&a, sizeof(a)) != 0) {
        e = errno;
        if (e == EINPROGRESS) {
            int waited = 0;
            e = ETIMEDOUT;
            while (!t->stop && waited < CONNECT_MS) {
                struct pollfd p = {fd, POLLOUT, 0};
                int r = poll(&p, 1, TICK_MS);
                if (r < 0 && errno != EINTR) {
                    e = errno;
                    break;
                }
                if (r > 0) {
                    socklen_t n = sizeof(e);
                    if (g_so.getsockopt(fd, SOL_SOCKET, SO_ERROR, &e, &n) != 0)
                        e = errno;
                    break;
                }
                waited += TICK_MS;
            }
        }
    }
    struct timeval rt = {0, TICK_MS * 1000}, st = {SEND_MS / 1000, (SEND_MS % 1000) * 1000};
    if (!e && (fcntl(fd, F_SETFL, fl) != 0 ||      /* blocking again: the pumps wait with the timeouts below */
               g_so.setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &rt, sizeof(rt)) != 0 ||
               g_so.setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &st, sizeof(st)) != 0))
        e = errno;             /* without the timeouts a pump could not notice the end */
    if (e) {
        close(fd);
        errno = e;
        return -1;
    }
    return fd;
}

/* The connection's end: both pumps joined, both sockets closed. Accept thread only. */
static void session_end(struct cp_telnet *t)
{
    if (t->wfd < 0)
        return;
    session_down(t);
    if (t->pumps > 0)
        pthread_join(t->to_cic, NULL);
    if (t->pumps > 1)
        pthread_join(t->to_phone, NULL);
    close(t->cfd);
    ap_net_close(t->wfd);
    LOGI(TAG, "[net.telnet] connection ended (%lu bytes to the CIC, %lu to the phone)", t->up_bytes, t->down_bytes);
    t->wfd = t->cfd = -1;
    t->pumps = 0;
}

static void session_begin(struct cp_telnet *t, int fd)
{
    int cfd = cic_connect(t);
    if (cfd < 0) {
        static const char no[] = "The CIC's telnet server does not answer.\r\n";
        int e = errno;
        LOGW(TAG, "[net.telnet] the CIC's telnet server does not answer on port %d (errno %d)", CIC_PORT, e);
        ap_net_send_all(fd, no, sizeof(no) - 1);
        ap_net_close(fd);
        return;
    }
    t->wfd = fd;
    t->cfd = cfd;
    t->down = 0;
    t->up_bytes = t->down_bytes = 0;
    if (pthread_create(&t->to_cic, NULL, pump_to_cic, t) == 0)
        t->pumps = 1;
    if (t->pumps == 1 && pthread_create(&t->to_phone, NULL, pump_to_phone, t) == 0)
        t->pumps = 2;
    if (t->pumps < 2) {
        LOGW(TAG, "[net.telnet] no thread for the connection");
        session_end(t);
        return;
    }
    LOGI(TAG, "[net.telnet] connection to the CIC's telnet server");
}

static void *accept_main(void *arg)
{
    struct cp_telnet *t = arg;
    thread_setup();
    int failed = 0;
    while (!t->stop) {
        if (t->wfd >= 0 && t->down)
            session_end(t);
        int fd = ap_net_accept(t->listen_fd, TICK_MS, NULL);
        if (fd == AP_NET_ACCEPT_TIMEOUT)
            continue;
        if (fd < 0) {          /* lwIP out of connections for a moment: tried again, said once */
            if (!failed++)
                LOGW(TAG, "[net.telnet] accept failed; trying again");
            struct timespec ts = {0, TICK_MS * 1000000L};
            nanosleep(&ts, NULL);
            continue;
        }
        ap_net_send_timeout(fd, SEND_MS);   /* a phone that went away must not hold a pump or cp_telnet_stop */
        if (t->wfd >= 0 && t->down)         /* the last one just ended: not "busy" */
            session_end(t);
        if (t->wfd >= 0) {                  /* one at a time */
            static const char busy[] = "Another telnet connection is open.\r\n";
            ap_net_send_all(fd, busy, sizeof(busy) - 1);
            ap_net_close(fd);
            continue;
        }
        session_begin(t, fd);
    }
    session_end(t);
    return NULL;
}

struct cp_telnet *cp_telnet_start(void)
{
    if (access(CP_TELNET_SWITCH, F_OK) != 0)
        return NULL;
    struct cp_telnet *t = calloc(1, sizeof(*t));
    if (!t)
        return NULL;
    t->wfd = t->cfd = -1;
    pthread_once(&g_so_once, so_load);
    if (!g_so.lib || !g_so.socket || !g_so.connect || !g_so.shutdown || !g_so.setsockopt || !g_so.getsockopt) {
        LOGW(TAG, "[net.telnet] %s or its socket calls not to be had: no telnet", CP_TELNET_LIBSOCKET);
        free(t);
        return NULL;
    }
    t->listen_fd = ap_net_tcp_listen(NULL, PORT, NULL);
    if (t->listen_fd < 0 || pthread_create(&t->tid, NULL, accept_main, t) != 0) {
        LOGW(TAG, "[net.telnet] port %d or the thread not to be had: no telnet", PORT);
        if (t->listen_fd >= 0)
            ap_net_close(t->listen_fd);
        free(t);
        return NULL;
    }
    LOGI(TAG, "telnet.on: the CIC's shell at telnet 192.168.50.1, while the phone is on our Wi-Fi");
    return t;
}

void cp_telnet_stop(struct cp_telnet *t)
{
    if (!t)
        return;
    t->stop = 1;
    pthread_join(t->tid, NULL);
    ap_net_close(t->listen_fd);
    free(t);
}
