#include "nt3ds_update.h"

#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nt_update.h"
#include "nt_update_key.h"
#include "sha256.h"

#define UP_HOST "http://lnt3ds-ranking.merimerixan.workers.dev"
#define UP_CHUNK 0x10000u
#define UP_STACK 0x8000u
#define UP_TRIES 4
#define UP_WAIT_NS (20ull * 1000 * 1000 * 1000)
#define UP_SPACE_MARGIN (16u * 1024 * 1024)

static const uint8_t s_key[32] = NT_UPDATE_PUBLIC_KEY;
static Thread s_thread;
static volatile int s_state, s_error, s_cancel;
static volatile uint32_t s_done, s_total;
static uint32_t s_current;
static Handle s_cia;
static bool s_cia_open, s_am;
static NtUpdate s_manifest;
static char s_text[NT_UPDATE_MANIFEST_MAX + 1u];
static uint32_t s_text_len;
static Sha256 s_sha;

typedef bool (*Sink)(const uint8_t *data, uint32_t len);

static void set_state(NtUpState s) { __atomic_store_n(&s_state, (int)s, __ATOMIC_RELEASE); }

static void fail(NtUpError e)
{
    s_error = (int)e;
    set_state(NT_UP_FAILED);
}

/* One GET from byte `from`; true only when the whole body arrived. *status: the HTTP answer. */
static bool http_get(const char *path, uint32_t from, Sink sink, uint32_t *status, char *sig, size_t sig_size)
{
    httpcContext ctx;
    char url[160], range[32];
    u32 st = 0;
    bool ok = false;
    Result r;
    uint8_t *buf;
    *status = 0u;
    snprintf(url, sizeof(url), "%s%s", UP_HOST, path);
    if (R_FAILED(httpcOpenContext(&ctx, HTTPC_METHOD_GET, url, 1))) return false;
    buf = (uint8_t *)malloc(UP_CHUNK);
    httpcAddRequestHeaderField(&ctx, "User-Agent", "nt3ds");
    if (from) {
        snprintf(range, sizeof(range), "bytes=%lu-", (unsigned long)from);
        httpcAddRequestHeaderField(&ctx, "Range", range);
    }
    if (buf && R_SUCCEEDED(httpcBeginRequest(&ctx)) &&
        R_SUCCEEDED(httpcGetResponseStatusCodeTimeout(&ctx, &st, UP_WAIT_NS))) {
        *status = st;
        if (st == (from ? 206u : 200u)) {
            if (sig && R_FAILED(httpcGetResponseHeader(&ctx, "X-Sig", sig, sig_size))) sig[0] = 0;
            ok = true;
            do {
                u32 before = 0, after = 0;
                httpcGetDownloadSizeState(&ctx, &before, NULL);
                r = httpcReceiveDataTimeout(&ctx, buf, UP_CHUNK, UP_WAIT_NS);
                httpcGetDownloadSizeState(&ctx, &after, NULL);
                if (s_cancel || (r != (Result)HTTPC_RESULTCODE_DOWNLOADPENDING && R_FAILED(r))) ok = false;
                else if (after > before && !sink(buf, after - before)) ok = false;
            } while (ok && r == (Result)HTTPC_RESULTCODE_DOWNLOADPENDING);
            if (ok) { /* a connection cut before Content-Length ends without an error */
                u32 got = 0, total = 0;
                if (R_SUCCEEDED(httpcGetDownloadSizeState(&ctx, &got, &total)) && total && got < total) ok = false;
            }
        }
    }
    free(buf);
    httpcCloseContext(&ctx);
    return ok;
}

static bool text_sink(const uint8_t *data, uint32_t len)
{
    if (s_text_len + len > NT_UPDATE_MANIFEST_MAX) return false;
    memcpy(s_text + s_text_len, data, len);
    s_text_len += len;
    s_text[s_text_len] = 0;
    return true;
}

static bool cia_sink(const uint8_t *data, uint32_t len)
{
    u32 written = 0;
    if (len > s_total - s_done) return false;
    if (R_FAILED(FSFILE_Write(s_cia, &written, s_done, data, len, 0)) || written != len) {
        s_error = NT_UP_INSTALL;
        return false;
    }
    sha256_update(&s_sha, data, len);
    s_done += len;
    return true;
}

static void discard(void)
{
    if (s_cia_open) (void)AM_CancelCIAInstall(s_cia);
    s_cia_open = false;
}

static bool enough_space(uint32_t need)
{
    FS_ArchiveResource res;
    if (R_FAILED(FSUSER_GetArchiveResource(&res, SYSTEM_MEDIATYPE_SD))) return true; /* the write will tell */
    return (u64)res.freeClusters * res.clusterSize >= (u64)need + UP_SPACE_MARGIN;
}

static void worker(void *unused)
{
    char sig[160] = "", path[64], sha[65];
    uint8_t digest[32];
    uint32_t status = 0u;
    int tries;
    bool got = false;
    (void)unused;
    s_text_len = 0u;
    if (!http_get("/v1/update", 0u, text_sink, &status, sig, sizeof(sig))) {
        fail(status ? NT_UP_SERVER : NT_UP_NET);
        return;
    }
    if (!nt_update_signature_ok(s_text, s_text_len, sig, s_key) || !nt_update_parse(s_text, &s_manifest) ||
        s_manifest.version <= s_current) { /* never install an older one */
        fail(NT_UP_CHECK);
        return;
    }
    s_total = s_manifest.size;
    s_done = 0u;
    if (!enough_space(s_manifest.size)) { fail(NT_UP_SPACE); return; }
    if (R_FAILED(AM_StartCiaInstall(MEDIATYPE_SD, &s_cia))) { fail(NT_UP_INSTALL); return; }
    s_cia_open = true;
    sha256_init(&s_sha);
    set_state(NT_UP_DOWNLOADING);
    snprintf(path, sizeof(path), "/v1/update/%lu/cia", (unsigned long)s_manifest.version);
    s_error = NT_UP_OK;
    for (tries = 0; tries < UP_TRIES && !got && !s_cancel; ++tries) {
        if (tries) svcSleepThread(3ull * 1000 * 1000 * 1000); /* a moment for the wifi to come back */
        got = http_get(path, s_done, cia_sink, &status, NULL, 0) || (s_done == s_total);
        if (s_error == NT_UP_INSTALL) break;
    }
    if (got && s_done == s_total) {
        sha256_final(&s_sha, digest);
        nt_update_hex(digest, sizeof(digest), sha);
        if (!strcmp(sha, s_manifest.sha256)) { set_state(NT_UP_READY); return; }
        discard();
        fail(NT_UP_CHECK);
        return;
    }
    discard();
    fail(s_error == NT_UP_INSTALL ? NT_UP_INSTALL : status >= 400u ? NT_UP_SERVER : NT_UP_NET);
}

static void join(void)
{
    if (!s_thread) return;
    (void)threadJoin(s_thread, U64_MAX);
    threadFree(s_thread);
    s_thread = NULL;
}

static void stop_services(void)
{
    if (!s_am) return;
    amExit();
    httpcExit();
    s_am = false;
    aptSetSleepAllowed(true);
    aptSetHomeAllowed(true);
}

bool nt3ds_update_start(uint32_t current_version)
{
    s32 prio = 0x30;
    const NtUpState st = nt3ds_update_state();
    if (st != NT_UP_IDLE && st != NT_UP_FAILED) return false;
    join();
    stop_services();
    s_current = current_version;
    s_cancel = 0;
    s_error = NT_UP_OK;
    s_done = s_total = 0u;
    if (R_FAILED(httpcInit(0x1000))) { fail(NT_UP_NET); return false; }
    if (R_FAILED(amInit())) { httpcExit(); fail(NT_UP_INSTALL); return false; }
    s_am = true;
    aptSetSleepAllowed(false); /* a sleeping console drops the download */
    aptSetHomeAllowed(false);
    set_state(NT_UP_CHECKING);
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    s_thread = threadCreate(worker, NULL, UP_STACK, prio + 1, -2, false);
    if (!s_thread) { fail(NT_UP_INSTALL); return false; }
    return true;
}

NtUpState nt3ds_update_state(void) { return (NtUpState)__atomic_load_n(&s_state, __ATOMIC_ACQUIRE); }
NtUpError nt3ds_update_error(void) { return (NtUpError)s_error; }

void nt3ds_update_progress(uint32_t *done, uint32_t *total)
{
    *done = s_done;
    *total = s_total;
}

bool nt3ds_update_commit(void)
{
    if (nt3ds_update_state() != NT_UP_READY) return false;
    join();
    s_cia_open = false;
    if (R_FAILED(AM_FinishCiaInstall(s_cia))) { fail(NT_UP_INSTALL); return false; }
    set_state(NT_UP_DONE);
    stop_services();
    return true;
}

void nt3ds_update_request_cancel(void) { s_cancel = 1; }

void nt3ds_update_cancel(void)
{
    s_cancel = 1;
    join(); /* at most one receive: it returns as soon as data arrives, or after UP_WAIT_NS */
    discard();
    stop_services();
    s_error = NT_UP_OK;
    set_state(NT_UP_IDLE);
}
