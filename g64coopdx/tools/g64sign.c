/* The release's signing tool (docs/updates.md). It signs SHA256SUMS with Monocypher's EdDSA (curve25519 with
 * BLAKE2b) and checks a signature against the public key in src/update/upkey.h.
 *
 *   g64sign keygen PRIVATE PUBLIC   writes a new key pair: the private key's seed to PRIVATE (mode 600) and the
 *                                   public key to PUBLIC, both in hex. It prints nothing of the private key.
 *   g64sign sign FILE SIG           signs FILE with the seed in the environment variable G64_UPDATE_KEY (64 hex
 *                                   digits) and writes the signature to SIG in hex.
 *   g64sign check FILE SIG [PUBLIC] checks the signature against the public key in upkey.h, or in the file PUBLIC.
 *
 * It runs on Linux only: keygen reads /dev/urandom. Build: cc -O2 -o g64sign tools/g64sign.c
 * third_party/monocypher/monocypher.c */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../third_party/monocypher/monocypher.h"
#include "../src/update/upkey.h"

#define FILE_MAX (16u << 20)

static int hex_value(int c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

/* Reads n bytes from hex text that may end with white space. Returns 0, or -1 when it isn't that. */
static int from_hex(const char *text, uint8_t *out, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        int a = hex_value((unsigned char)text[2 * i]), b = a < 0 ? -1 : hex_value((unsigned char)text[2 * i + 1]);
        if (a < 0 || b < 0)
            return -1;
        out[i] = (uint8_t)(a << 4 | b);
    }
    text += 2 * n;
    while (*text == '\n' || *text == '\r' || *text == ' ')
        text++;
    return *text ? -1 : 0;
}

static void to_hex(const uint8_t *in, size_t n, char *out) {
    static const char digits[] = "0123456789abcdef";
    size_t i;
    for (i = 0; i < n; i++) {
        out[2 * i] = digits[in[i] >> 4];
        out[2 * i + 1] = digits[in[i] & 15];
    }
    out[2 * n] = 0;
}

/* The whole file, with a 0 after it. NULL when it can't be read or is too large. */
static uint8_t *read_file(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    uint8_t *buf;
    size_t n = 0, got;
    if (!f)
        return NULL;
    buf = malloc(FILE_MAX + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    while ((got = fread(buf + n, 1, FILE_MAX + 1 - n, f)) > 0 && n + got <= FILE_MAX)
        n += got;
    fclose(f);
    if (n + got > FILE_MAX) {
        free(buf);
        return NULL;
    }
    buf[n] = 0;
    *len = n;
    return buf;
}

static int write_text(const char *path, const char *text, int mode) {
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, mode);
    size_t n = strlen(text);
    if (fd < 0)
        return -1;
    if (fchmod(fd, mode) != 0 || write(fd, text, n) != (ssize_t)n || write(fd, "\n", 1) != 1) {
        close(fd);
        return -1;
    }
    return close(fd);
}

static int keygen(const char *privPath, const char *pubPath) {
    uint8_t seed[32], secret[64], pub[32];
    char hex[129];
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0 || read(fd, seed, sizeof seed) != (ssize_t)sizeof seed) {
        fprintf(stderr, "g64sign: no random bytes\n");
        return 1;
    }
    close(fd);
    umask(077);
    to_hex(seed, 32, hex);
    /* crypto_eddsa_key_pair wipes the seed: its hex is made first. */
    crypto_eddsa_key_pair(secret, pub, seed);
    if (write_text(privPath, hex, 0600) != 0) {
        fprintf(stderr, "g64sign: can't write %s\n", privPath);
        return 1;
    }
    crypto_wipe(hex, sizeof hex);
    crypto_wipe(secret, sizeof secret);
    to_hex(pub, 32, hex);
    if (write_text(pubPath, hex, 0644) != 0) {
        fprintf(stderr, "g64sign: can't write %s\n", pubPath);
        return 1;
    }
    printf("public key: %s\n", hex);
    return 0;
}

static int sign(const char *path, const char *sigPath) {
    const char *key = getenv("G64_UPDATE_KEY");
    uint8_t seed[32], secret[64], pub[32], sig[64];
    char hex[129];
    size_t len;
    uint8_t *data;
    if (!key || from_hex(key, seed, 32) != 0) {
        fprintf(stderr, "g64sign: G64_UPDATE_KEY doesn't hold a key\n");
        return 1;
    }
    data = read_file(path, &len);
    if (!data) {
        fprintf(stderr, "g64sign: can't read %s\n", path);
        return 1;
    }
    crypto_eddsa_key_pair(secret, pub, seed);
    crypto_eddsa_sign(sig, secret, data, len);
    crypto_wipe(secret, sizeof secret);
    free(data);
    to_hex(sig, 64, hex);
    if (write_text(sigPath, hex, 0644) != 0) {
        fprintf(stderr, "g64sign: can't write %s\n", sigPath);
        return 1;
    }
    to_hex(pub, 32, hex);
    printf("signed with the key whose public key is %s\n", hex);
    return 0;
}

static int check(const char *path, const char *sigPath, const char *pubPath) {
    uint8_t pub[32], sig[64];
    size_t len, sigLen;
    uint8_t *data, *sigText;
    int ok;
    memcpy(pub, g64UpdatePublicKey, 32);
    if (pubPath) {
        size_t pubLen;
        uint8_t *text = read_file(pubPath, &pubLen);
        if (!text || from_hex((const char *)text, pub, 32) != 0) {
            fprintf(stderr, "g64sign: %s doesn't hold a public key\n", pubPath);
            free(text);
            return 1;
        }
        free(text);
    }
    data = read_file(path, &len);
    sigText = read_file(sigPath, &sigLen);
    if (!data || !sigText || from_hex((const char *)sigText, sig, 64) != 0) {
        fprintf(stderr, "g64sign: can't read %s or %s\n", path, sigPath);
        free(data);
        free(sigText);
        return 1;
    }
    ok = crypto_eddsa_check(sig, pub, data, len) == 0;
    free(data);
    free(sigText);
    printf("%s\n", ok ? "good signature" : "BAD SIGNATURE");
    return ok ? 0 : 1;
}

int main(int argc, char **argv) {
    if (argc == 4 && !strcmp(argv[1], "keygen"))
        return keygen(argv[2], argv[3]);
    if (argc == 4 && !strcmp(argv[1], "sign"))
        return sign(argv[2], argv[3]);
    if ((argc == 4 || argc == 5) && !strcmp(argv[1], "check"))
        return check(argv[2], argv[3], argc == 5 ? argv[4] : NULL);
    fprintf(stderr, "usage: g64sign keygen PRIVATE PUBLIC | sign FILE SIG | check FILE SIG [PUBLIC]\n");
    return 2;
}
