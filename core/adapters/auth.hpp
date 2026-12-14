#pragma once
#include "../domain/types.hpp"
#include <openssl/curve25519.h>
#include <openssl/ssl.h>
struct Identity {
    uint8_t pub[32], priv[64];
    explicit Identity(fs::path dir);
    ~Identity() { OPENSSL_cleanse(priv, sizeof priv); }
    S id() const { return hex(pub, 32); }
};
S authenticate(SSL *ssl, bool host, const S &password, const Identity &self);
void certificate(SSL_CTX *ctx);
