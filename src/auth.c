#include "unishop/auth.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <string.h>

enum { SECRET_BYTES = 16, TOKEN_BYTES = 15, HASH_ROUNDS = 600000 };

static void hex_encode(const unsigned char *bytes, size_t count, char *out) {
    const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < count; ++i) {
        out[2 * i] = digits[bytes[i] >> 4];
        out[2 * i + 1] = digits[bytes[i] & 15];
    }
    out[2 * count] = '\0';
}

static int password_hash(const char *password, const char *salt, char hash[65]) {
    unsigned char digest[SECRET_BYTES];
    if (PKCS5_PBKDF2_HMAC(password, -1, (const unsigned char *)salt, 32,
                          HASH_ROUNDS, EVP_sha256(), sizeof(digest), digest) != 1) {
        return US_ERR_STATE;
    }
    memcpy(hash, salt, 32);
    hex_encode(digest, sizeof(digest), hash + 32);
    return US_OK;
}

static int new_password_hash(const char *password, char hash[65]) {
    unsigned char bytes[SECRET_BYTES];
    char salt[33];
    if (RAND_bytes(bytes, sizeof(bytes)) != 1) {
        return US_ERR_STATE;
    }
    hex_encode(bytes, sizeof(bytes), salt);
    return password_hash(password, salt, hash);
}

static us_user_t *find_user(us_auth_t *auth, const char *username) {
    size_t i;
    for (i = 0; i < auth->count; ++i) {
        if (strcmp(auth->users[i].username, username) == 0) {
            return &auth->users[i];
        }
    }
    return NULL;
}

void us_auth_init(us_auth_t *auth) {
    if (auth) {
        auth->count = 0;
    }
}

int us_auth_register(us_auth_t *auth, const char *username, const char *password,
                     const char *email) {
    us_user_t *user;
    char hash[65];
    if (!auth || !username || !*username || !password || !email || !*email ||
        strlen(username) >= US_USER_MAX || strlen(email) >= US_EMAIL_MAX || strlen(password) <= 8) {
        return US_ERR_ARGUMENT;
    }
    if (find_user(auth, username)) {
        return US_ERR_STATE;
    }
    if (auth->count >= US_USERS_MAX) {
        return US_ERR_RANGE;
    }
    int rc = new_password_hash(password, hash);
    if (rc != US_OK) {
        return rc;
    }
    user = &auth->users[auth->count++];
    strcpy(user->username, username);
    memcpy(user->password_hash, hash, sizeof(hash));
    strcpy(user->email, email);
    user->failed_attempts = 0;
    user->locked_until = 0;
    user->reset_token[0] = '\0';
    user->reset_expires = 0;
    return US_OK;
}

int us_auth_login(us_auth_t *auth, const char *username, const char *password, time_t now) {
    char digest[65];
    us_user_t *user;
    if (!auth || !username || !password) {
        return US_ERR_ARGUMENT;
    }
    user = find_user(auth, username);
    if (!user || (user->locked_until && now < user->locked_until)) {
        return US_ERR_AUTH;
    }
    if (password_hash(password, user->password_hash, digest) != US_OK) {
        return US_ERR_STATE;
    }
    if (CRYPTO_memcmp(digest, user->password_hash, sizeof(digest)) != 0) {
        if (user->locked_until) {
            user->failed_attempts = 0;
            user->locked_until = 0;
        }
        if (++user->failed_attempts >= 5) {
            time_t deadline;
            if (__builtin_add_overflow(now, 600, &deadline)) {
                user->failed_attempts = 4;
                return US_ERR_RANGE;
            }
            user->locked_until = deadline;
        }
        return US_ERR_AUTH;
    }
    user->failed_attempts = 0;
    user->locked_until = 0;
    return US_OK;
}

int us_auth_issue_reset(us_auth_t *auth, const char *username, time_t now,
                        char *token, size_t token_size) {
    us_user_t *user;
    unsigned char bytes[TOKEN_BYTES];
    time_t expires;
    if (!auth || !username || !token || token_size < 2 * TOKEN_BYTES + 1) {
        return US_ERR_ARGUMENT;
    }
    user = find_user(auth, username);
    if (!user) {
        return US_ERR_NOT_FOUND;
    }
    if (__builtin_add_overflow(now, 900, &expires)) {
        return US_ERR_RANGE;
    }
    if (RAND_bytes(bytes, sizeof(bytes)) != 1) {
        return US_ERR_STATE;
    }
    hex_encode(bytes, sizeof(bytes), user->reset_token);
    user->reset_expires = expires;
    memmove(token, user->reset_token, 2 * TOKEN_BYTES + 1);
    return US_OK;
}

int us_auth_reset_password(us_auth_t *auth, const char *username, const char *token,
                           const char *new_password, time_t now) {
    us_user_t *user;
    if (!auth || !username || !token || !new_password || strlen(new_password) <= 8) {
        return US_ERR_ARGUMENT;
    }
    user = find_user(auth, username);
    if (!user || !user->reset_token[0] || now >= user->reset_expires ||
        strlen(token) != 2 * TOKEN_BYTES ||
        CRYPTO_memcmp(user->reset_token, token, 2 * TOKEN_BYTES) != 0) {
        return US_ERR_AUTH;
    }
    int rc = new_password_hash(new_password, user->password_hash);
    if (rc != US_OK) {
        return rc;
    }
    OPENSSL_cleanse(user->reset_token, sizeof(user->reset_token));
    user->reset_expires = 0;
    user->failed_attempts = 0;
    user->locked_until = 0;
    return US_OK;
}
