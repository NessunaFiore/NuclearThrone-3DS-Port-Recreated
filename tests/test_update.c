/* The signed manifest of the Update button: a real Node signature, then every way it must be refused. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "nt_update.h"
#include "sha256.h"

static const char *const MANIFEST = "version=501\ncia=3 ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\n";
static const char *const SIG = "6e63ff5da586c40dfcddd1477458831bd9045265ef2935239c182e1b8285ce3d86dc820eeb612646ecac3849381e7f6bc2fb99d0ca7c672339198ce461be7e0c";
static const uint8_t KEY[32] = {1, 44, 158, 48, 185, 186, 42, 240, 23, 151, 204, 62, 234, 11, 143, 165, 128, 115, 127, 6, 84, 169, 110, 233, 241, 170, 111, 188, 50, 247, 168, 230};

int main(void)
{
    static const uint8_t none[32] = {0};
    NtUpdate u;
    char text[NT_UPDATE_MANIFEST_MAX], bad[129], hex[65];
    uint8_t digest[32];
    Sha256 s;

    assert(nt_update_signature_ok(MANIFEST, strlen(MANIFEST), SIG, KEY));
    assert(!nt_update_signature_ok(MANIFEST, strlen(MANIFEST), SIG, none)); /* no key yet: nothing installs */
    strcpy(text, MANIFEST);
    text[8] = '9'; /* a changed version */
    assert(!nt_update_signature_ok(text, strlen(text), SIG, KEY));
    strcpy(bad, SIG);
    bad[0] = bad[0] == '0' ? '1' : '0';
    assert(!nt_update_signature_ok(MANIFEST, strlen(MANIFEST), bad, KEY));
    assert(!nt_update_signature_ok(MANIFEST, strlen(MANIFEST), "abcd", KEY));

    assert(nt_update_parse(MANIFEST, &u) && u.version == 501u && u.size == 3u);
    sha256_init(&s);
    sha256_update(&s, "a", 1u); /* in pieces, as it arrives */
    sha256_update(&s, "bc", 2u);
    sha256_final(&s, digest);
    nt_update_hex(digest, sizeof(digest), hex);
    assert(strcmp(hex, u.sha256) == 0);

    assert(!nt_update_parse("", &u));
    assert(!nt_update_parse("version=501\n", &u));
    assert(!nt_update_parse("version=501\ncia=0 0\n", &u));
    assert(!nt_update_parse("version=501\ncia=999999999999 ab\n", &u));
    snprintf(text, sizeof(text), "%sx", MANIFEST); /* trailing bytes */
    assert(!nt_update_parse(text, &u));
    puts("test_update: OK");
    return 0;
}
