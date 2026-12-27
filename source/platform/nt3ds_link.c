#include "nt3ds_link.h"

#include <3ds.h>
#include <errno.h>
#include <fcntl.h>
#include <malloc.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "nt_online.h"

#define SOC_BYTES 0x80000u
#define RELAY_HOST "nt3ds-relay.merimerixan.workers.dev"

static u32 *s_soc;
static int s_fd = -1;
static bool s_online;
static NtOnline s_net;

/* The online calls that wait on the network (DNS, connect, the relay's answer) run on their own thread. While it
   lives, s_net and the socket are its alone. */
typedef struct LinkJob { NtLinkJob kind; char name[32]; char code[16]; } LinkJob;
static Thread s_thread;
static volatile bool s_done, s_cancel;
static bool s_ok;
static LinkJob s_job, s_next; /* s_next waits for a cancelled job to let go */
static NtLinkJob s_report;
static struct { char name[sizeof(((NtUdsRoom *)0)->name)]; char code[NT_ONLINE_CODE_LEN + 1u]; unsigned ms; } s_list[NT_UDS_MAX_ROOMS];
static unsigned s_list_ms;
static bool s_private;
static size_t s_list_count;
static char s_trace[48] = "-"; /* the last network step that failed, for the screen and the log */

static void trace(const char *step, int code) { (void)snprintf(s_trace, sizeof(s_trace), "%s %d", step, code); }

/* ---- sockets for NtOnline ---- */
static void tcp_close(void *ctx)
{
    (void)ctx;
    if (s_fd >= 0) close(s_fd);
    s_fd = -1;
}

static bool tcp_open(void *ctx)
{
    struct addrinfo hints, *res = NULL;
    const int on = 1;
    int error;
    tcp_close(ctx);
    if (s_cancel) return false;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    error = getaddrinfo(RELAY_HOST, "80", &hints, &res);
    if (error != 0) { trace("dns", error); return false; }
    s_fd = socket(res->ai_family, res->ai_socktype, 0);
    if (s_fd < 0) trace("socket", errno);
    /* Connect while still blocking: a non blocking connect reports "try again" (errno 11) on the console. */
    else if (connect(s_fd, res->ai_addr, res->ai_addrlen) != 0) { trace("connect", errno); tcp_close(ctx); }
    freeaddrinfo(res);
    if (s_fd < 0) return false;
    fcntl(s_fd, F_SETFL, fcntl(s_fd, F_GETFL, 0) | O_NONBLOCK);
    (void)setsockopt(s_fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof(on));
    trace("ok", 0);
    return true;
}

static int tcp_read(void *ctx, uint8_t *buf, size_t capacity)
{
    ssize_t got;
    (void)ctx;
    if (s_fd < 0 || s_cancel) return -1;
    got = recv(s_fd, buf, capacity, 0);
    if (got > 0) return (int)got;
    return got < 0 && (errno == EWOULDBLOCK || errno == EAGAIN) ? 0 : -1;
}

static int tcp_write(void *ctx, const uint8_t *buf, size_t size)
{
    ssize_t sent;
    (void)ctx;
    if (s_fd < 0 || s_cancel) return -1;
    sent = send(s_fd, buf, size, 0);
    if (sent >= 0) return (int)sent;
    return errno == EWOULDBLOCK || errno == EAGAIN ? 0 : -1;
}

static uint32_t tcp_ms(void *ctx) { (void)ctx; return (uint32_t)osGetTime(); }
static void tcp_wait(void *ctx) { (void)ctx; svcSleepThread(5000000LL); }

static bool net_start(void)
{
    const NtOnlineIo io = {NULL, tcp_open, tcp_read, tcp_write, tcp_close, tcp_ms, tcp_wait};
    if (s_soc) return true;
    s_soc = (u32 *)memalign(0x1000, SOC_BYTES);
    if (!s_soc) { trace("memoria", 0); return false; }
    const Result started = socInit(s_soc, SOC_BYTES);
    if (R_FAILED(started)) {
        trace("socinit", (int)started);
        free(s_soc);
        s_soc = NULL;
        return false;
    }
    nt_online_init(&s_net, &io, (uint32_t)svcGetSystemTick() ^ (uint32_t)osGetTime());
    return true;
}

/* ---- the worker ---- */
static void job_run(void *arg)
{
    (void)arg;
    switch (s_job.kind) {
    case NT_LINK_JOB_HOST: s_net.hidden = s_private; s_ok = nt_online_host(&s_net, s_job.name); break;
    case NT_LINK_JOB_JOIN: s_ok = nt_online_join(&s_net, s_job.code); break;
    case NT_LINK_JOB_LIST: (void)nt_online_list(&s_net); s_ok = true; break;
    default: s_ok = false; break;
    }
    s_done = true;
}

static bool job_launch(void)
{
    s32 priority = 0x30;
    s_done = s_cancel = false;
    (void)svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
    s_thread = threadCreate(job_run, NULL, 0x8000, priority + 1, -2, false);
    if (!s_thread) { trace("thread", 0); return false; }
    return true;
}

static bool job_request(const LinkJob *job)
{
    if (s_thread) { /* the old one gives up, then this one starts */
        s_cancel = true;
        s_next = *job;
        return true;
    }
    s_job = *job;
    return job_launch();
}

/* Collects a finished thread. */
static void job_pump(void)
{
    size_t i;
    if (!s_thread || !s_done) return;
    (void)threadJoin(s_thread, U64_MAX);
    threadFree(s_thread);
    s_thread = NULL;
    if (s_cancel) {
        s_cancel = false;
        nt_online_stop(&s_net);
        if (s_next.kind != NT_LINK_JOB_NONE) {
            s_job = s_next;
            s_next.kind = NT_LINK_JOB_NONE;
            if (!job_launch()) { s_report = s_job.kind; s_ok = false; }
        }
        return;
    }
    if (s_job.kind == NT_LINK_JOB_LIST) {
        s_list_count = s_net.room_count < NT_UDS_MAX_ROOMS ? s_net.room_count : NT_UDS_MAX_ROOMS;
        for (i = 0u; i < s_list_count; ++i) {
            (void)snprintf(s_list[i].name, sizeof(s_list[i].name), "%s", s_net.rooms[i].name);
            memcpy(s_list[i].code, s_net.rooms[i].code, sizeof(s_list[i].code));
            s_list[i].ms = s_net.rooms[i].ms;
        }
        s_list_ms = s_net.state == NT_ONLINE_FAILED ? 0u : s_net.list_ms;
    }
    s_report = s_job.kind;
}

int nt_link_job(NtLinkJob *kind)
{
    job_pump();
    if (s_report == NT_LINK_JOB_NONE) return 0;
    if (kind) *kind = s_report;
    s_report = NT_LINK_JOB_NONE;
    return s_ok ? 1 : -1;
}

/* ---- the link ---- */
bool nt_link_select(bool online)
{
    nt_link_stop();
    s_online = online;
    return !online || net_start();
}

bool nt_link_online(void) { return s_online; }

bool nt_link_host(const char *name)
{
    LinkJob job = {NT_LINK_JOB_HOST, "", ""};
    if (!s_online) return nt3ds_uds_host(name);
    if (!s_soc) return false;
    (void)snprintf(job.name, sizeof(job.name), "%s", name ? name : "");
    return job_request(&job);
}

size_t nt_link_scan(NtUdsRoom *rooms, size_t max) { return s_online ? 0u : nt3ds_uds_scan(rooms, max); }

bool nt_link_scan_start(void)
{
    const LinkJob job = {NT_LINK_JOB_LIST, "", ""};
    return s_online && s_soc && job_request(&job);
}

size_t nt_link_rooms(NtUdsRoom *rooms, size_t max)
{
    size_t i;
    const size_t n = s_list_count < max ? s_list_count : max;
    for (i = 0u; i < n; ++i) memcpy(rooms[i].name, s_list[i].name, sizeof(rooms[i].name)); /* same size, already terminated */
    return n;
}

void nt_link_private(bool hidden) { s_private = hidden; }

unsigned nt_link_list_ms(void) { return s_online ? s_list_ms : 0u; }

unsigned nt_link_room_ms(size_t index) { return s_online && index < s_list_count ? s_list[index].ms : 0u; }

bool nt_link_join_room(size_t index)
{
    if (!s_online) return nt3ds_uds_join_room(index);
    return index < s_list_count && nt_link_join_code(s_list[index].code);
}

bool nt_link_join_code(const char *typed)
{
    LinkJob job = {NT_LINK_JOB_JOIN, "", ""};
    if (!s_online || !s_soc || !typed) return false;
    (void)snprintf(job.code, sizeof(job.code), "%s", typed);
    return job_request(&job);
}

const char *nt_link_code(void)
{
    return s_online && !s_thread && (s_net.state == NT_ONLINE_WAITING || s_net.state == NT_ONLINE_PAIRED) ? s_net.code : "";
}

unsigned nt_link_ping(void) { return s_online && !s_thread ? s_net.rtt_ms : 0u; }

bool nt_link_away(void) { return s_online && !s_thread && s_net.state == NT_ONLINE_PAIRED && s_net.away; }

const char *nt_link_problem(bool english)
{
    if (!s_online || s_thread) return NULL;
    switch (s_net.error) {
    case NT_ONLINE_NO_NETWORK: return english ? "NO CONNECTION" : "SIN CONEXION";
    case NT_ONLINE_NO_ROOM: return english ? "ROOM NOT FOUND" : "LA SALA NO EXISTE";
    case NT_ONLINE_ROOM_FULL: return english ? "THE ROOM IS FULL" : "LA SALA ESTA LLENA";
    case NT_ONLINE_BUSY: return english ? "SERVER BUSY, TRY LATER" : "SERVIDOR OCUPADO";
    case NT_ONLINE_PEER_LEFT: return english ? "THE OTHER PLAYER LEFT" : "EL OTRO JUGADOR SE FUE";
    case NT_ONLINE_LOST: return english ? "CONNECTION LOST" : "SE PERDIO LA CONEXION";
    default: return NULL;
    }
}

NtUdsState nt_link_poll(void)
{
    if (!s_online) return nt3ds_uds_poll();
    job_pump();
    if (s_thread) return NT_UDS_IDLE;
    switch (nt_online_poll(&s_net)) {
    case NT_ONLINE_WAITING: return NT_UDS_HOSTING;
    case NT_ONLINE_PAIRED: return NT_UDS_CONNECTED;
    case NT_ONLINE_FAILED: return NT_UDS_ERROR;
    default: return NT_UDS_IDLE;
    }
}

size_t nt_link_recv(uint8_t *buf, size_t capacity)
{
    if (!s_online) return nt3ds_uds_recv(buf, capacity);
    if (s_thread) return 0u;
    if (!s_net.queue_count) (void)nt_online_poll(&s_net); /* the screens read without polling */
    return nt_online_recv(&s_net, buf, capacity);
}

bool nt_link_send(const uint8_t *buf, size_t size)
{
    return s_online ? !s_thread && nt_online_send(&s_net, buf, size) : nt3ds_uds_send(buf, size);
}

void nt_link_stop(void)
{
    if (s_online) {
        s_report = s_next.kind = NT_LINK_JOB_NONE;
        s_list_count = 0u;
        if (s_thread) s_cancel = true; /* it lets go on its own; job_pump closes the room */
        else if (s_soc) nt_online_stop(&s_net);
    } else {
        nt3ds_uds_stop();
    }
}

const char *nt_link_trace(void) { return s_trace; }

void nt_link_exit(void)
{
    nt_link_stop();
    if (s_thread) {
        s_cancel = true;
        if (R_FAILED(threadJoin(s_thread, 3000000000ULL))) return; /* still stuck in the network: leave it */
        threadFree(s_thread);
        s_thread = NULL;
        s_cancel = false;
    }
    tcp_close(NULL);
    if (s_soc) {
        socExit();
        free(s_soc);
        s_soc = NULL;
    }
}
