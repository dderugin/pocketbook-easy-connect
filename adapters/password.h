/* Easy Connect password verification shared by the Dropbear/vsftpd adapters.
 * GPL-2.0-or-later. No fallback to the firmware account password. */
#ifndef EC_PASSWORD_H
#define EC_PASSWORD_H
#include <openssl/evp.h>
#include <openssl/crypto.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static int ec_unhex(const char *text,unsigned char *out,size_t count) {
    size_t i;
    if (strlen(text)!=count*2) return 0;
    for (i=0;i<count;++i) {
        unsigned int value;
        char a=text[i*2],b=text[i*2+1];
        if (!((a>='0'&&a<='9')||(a>='a'&&a<='f')) ||
            !((b>='0'&&b<='9')||(b>='a'&&b<='f'))) return 0;
        if (sscanf(text+i*2,"%2x",&value)!=1) return 0;
        out[i]=(unsigned char)value;
    }
    return 1;
}
typedef struct {
    int iterations;
    unsigned char salt[16];
    unsigned char hash[32];
} ec_password_verifier;

static inline int ec_password_load(const char *path, ec_password_verifier *verifier) {
    char record[160], version[4], salt_hex[33], hash_hex[65], extra;
    struct stat st;
    if (!path || *path != '/') return 0;
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return 0;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_uid != geteuid() ||
        (st.st_mode & 0077) || st.st_size <= 0 || st.st_size >= (off_t)sizeof record) {
        close(fd);
        return 0;
    }
    ssize_t size = read(fd, record, sizeof record - 1);
    close(fd);
    if (size != st.st_size || memchr(record, 0, (size_t)size)) return 0;
    record[size] = 0;
    int valid = sscanf(record, "%3[^$]$%d$%32[^$]$%64s %c",
                       version, &verifier->iterations, salt_hex, hash_hex, &extra) == 4 &&
                !strcmp(version, "ec1") &&
                verifier->iterations >= 210000 && verifier->iterations <= 1000000 &&
                ec_unhex(salt_hex, verifier->salt, sizeof verifier->salt) &&
                ec_unhex(hash_hex, verifier->hash, sizeof verifier->hash);
    OPENSSL_cleanse(record, sizeof record);
    OPENSSL_cleanse(hash_hex, sizeof hash_hex);
    return valid;
}

static inline int ec_password_verify(const ec_password_verifier *verifier,
                                     const char *password, size_t length) {
    if (!length || length > 1024) return 0;
    unsigned char derived[32];
    int valid = PKCS5_PBKDF2_HMAC(password, (int)length, verifier->salt, sizeof verifier->salt,
                                  verifier->iterations, EVP_sha256(), sizeof derived, derived) == 1 &&
                CRYPTO_memcmp(verifier->hash, derived, sizeof derived) == 0;
    OPENSSL_cleanse(derived, sizeof derived);
    return valid;
}

static inline int ec_password_matches(const char *password, size_t length) {
    if (!length || length > 1024) return 0;
    ec_password_verifier verifier;
    int valid = ec_password_load(getenv("EASY_CONNECT_PASSWORD_FILE"), &verifier) &&
                ec_password_verify(&verifier, password, length);
    OPENSSL_cleanse(&verifier, sizeof verifier);
    return valid;
}
#endif
