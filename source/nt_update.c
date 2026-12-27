#include "nt_update.h"

#include <string.h>

#include "monocypher-ed25519.h"

static int hex_value(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static bool number(const char **p, uint32_t max, uint32_t *out)
{
    uint32_t v = 0u;
    if (**p < '0' || **p > '9') return false;
    while (**p >= '0' && **p <= '9') {
        const uint32_t d = (uint32_t)(*(*p)++ - '0');
        if (v > (max - d) / 10u) return false;
        v = v * 10u + d;
    }
    *out = v;
    return true;
}

bool nt_update_parse(const char *text, NtUpdate *out)
{
    NtUpdate u;
    unsigned i;
    memset(&u, 0, sizeof(u));
    if (!text || strncmp(text, "version=", 8) != 0) return false;
    text += 8;
    if (!number(&text, 100000u, &u.version) || strncmp(text, "\ncia=", 5) != 0) return false;
    text += 5;
    if (!number(&text, NT_UPDATE_CIA_MAX, &u.size) || u.size == 0u || *text++ != ' ') return false;
    for (i = 0u; i < 64u; ++i) {
        if (hex_value(text[i]) < 0) return false;
        u.sha256[i] = text[i];
    }
    if (strcmp(text + 64, "\n") != 0) return false;
    *out = u;
    return true;
}

bool nt_update_signature_ok(const char *text, size_t len, const char *sig_hex, const uint8_t key[32])
{
    uint8_t sig[64], any = 0u;
    unsigned i;
    for (i = 0u; i < 32u; ++i) any |= key[i];
    if (!any || !sig_hex || strlen(sig_hex) != 128u) return false;
    for (i = 0u; i < 64u; ++i) {
        const int hi = hex_value(sig_hex[2u * i]), lo = hex_value(sig_hex[2u * i + 1u]);
        if (hi < 0 || lo < 0) return false;
        sig[i] = (uint8_t)(hi * 16 + lo);
    }
    return crypto_ed25519_check(sig, key, (const uint8_t *)text, len) == 0;
}

void nt_update_hex(const uint8_t *bytes, size_t len, char *out)
{
    static const char digits[] = "0123456789abcdef";
    size_t i;
    for (i = 0u; i < len; ++i) {
        out[2u * i] = digits[bytes[i] >> 4];
        out[2u * i + 1u] = digits[bytes[i] & 15u];
    }
    out[2u * len] = 0;
}
