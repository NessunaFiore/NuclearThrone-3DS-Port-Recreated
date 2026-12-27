#ifndef NT_UPDATE_H
#define NT_UPDATE_H

/* The signed update manifest (platform free). The text is exactly:
     version=<major * 100 + minor>
     cia=<bytes> <sha256, 64 lowercase hex>
   and travels with its Ed25519 signature (128 hex) because the console only speaks plain HTTP. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NT_UPDATE_MANIFEST_MAX 256u
#define NT_UPDATE_CIA_MAX (400u * 1024u * 1024u)

typedef struct NtUpdate {
    uint32_t version, size;
    char sha256[65];
} NtUpdate;

bool nt_update_parse(const char *text, NtUpdate *out);
/* False for a malformed signature, a wrong one, or an all-zero key. */
bool nt_update_signature_ok(const char *text, size_t len, const char *sig_hex, const uint8_t key[32]);
void nt_update_hex(const uint8_t *bytes, size_t len, char *out); /* out: 2 * len + 1 */

#endif
