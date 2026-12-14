#include "auth.hpp"
#include <openssl/crypto.h>
#include <openssl/hmac.h>
#include <openssl/mem.h>
#include <openssl/x509.h>
Identity::Identity(fs::path dir) {
    auto file = dir / "identity";
    uint8_t seed[32];
    if (fs::exists(file)) {
        check(bool(std::ifstream(file, std::ios::binary).read((char *)seed, 32)), "身份文件读取失败");
    } else {
        RAND_bytes(seed, 32);
        auto tmp = dir / "identity.new";
        check(bool(std::ofstream(tmp, std::ios::binary).write((char *)seed, 32).flush()), "无法写入身份文件");
        fs::rename(tmp, file);
    }
    ED25519_keypair_from_seed(pub, priv, seed);
    OPENSSL_cleanse(seed, 32);
}
// The leaf is temporary. The PAKE confirmation authenticates the TLS exporter.
void certificate(SSL_CTX *ctx) {
    uint8_t pub[32], priv[64];
    ED25519_keypair(pub, priv);
    bssl::UniquePtr<EVP_PKEY> key(EVP_PKEY_new_raw_private_key(EVP_PKEY_ED25519, nullptr, priv, 32));
    OPENSSL_cleanse(priv, 64);
    bssl::UniquePtr<X509> x(X509_new());
    check(key && x && X509_set_version(x.get(), 2) && ASN1_INTEGER_set(X509_get_serialNumber(x.get()), 1));
    X509_gmtime_adj(X509_get_notBefore(x.get()), -60);
    X509_gmtime_adj(X509_get_notAfter(x.get()), 86400);
    auto name = X509_get_subject_name(x.get());
    check(X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC, (const uint8_t *)"Near", -1, -1, 0));
    check(X509_set_issuer_name(x.get(), name) && X509_set_pubkey(x.get(), key.get()));
    check(X509_sign(x.get(), key.get(), nullptr) > 0 && SSL_CTX_use_certificate(ctx, x.get()) &&
              SSL_CTX_use_PrivateKey(ctx, key.get()),
          "临时证书生成失败");
}
static void exchange(SSL *ssl, bool host, uint8_t *local, uint8_t *remote, int n) {
    auto send = [&] { check(SSL_write(ssl, local, n) == n, "握手发送失败"); };
    if (!host)
        send();
    for (int i = 0; i < n;) {
        int r = SSL_read(ssl, remote + i, n - i);
        check(r > 0, "配对失败或超时");
        i += r;
    }
    if (host)
        send();
}
S authenticate(SSL *ssl, bool host, const S &password, const Identity &self) {
    uint8_t channel[32];
    constexpr char label[] = "EXPORTER-Near-v1";
    check(SSL_export_keying_material(ssl, channel, 32, label, sizeof(label) - 1, nullptr, 0, 0));
    const S me = host ? "Near1/Host" : "Near1/Join", other = host ? "Near1/Join" : "Near1/Host";
    bssl::UniquePtr<SPAKE2_CTX> ctx(SPAKE2_CTX_new(host ? spake2_role_bob : spake2_role_alice, bytes(me),
                                                   me.size(), bytes(other), other.size()));
    uint8_t tx[32], rx[32], secret[64];
    size_t n = 0;
    check(ctx && SPAKE2_generate_msg(ctx.get(), tx, &n, 32, bytes(password), password.size()) && n == 32);
    exchange(ssl, host, tx, rx, 32);
    check(SPAKE2_process_msg(ctx.get(), secret, &n, 64, rx, 32), "无效配对请求");
    auto confirm = [&](S role) {
        role.append((const char *)channel, 32);
        std::array<uint8_t, 32> mac{};
        check(HMAC(EVP_sha256(), secret, n, bytes(role), role.size(), mac.data(), nullptr) != nullptr);
        return mac;
    };
    auto mine = confirm(me), expected = confirm(other);
    OPENSSL_cleanse(secret, 64);
    exchange(ssl, host, mine.data(), rx, 32);
    check(CRYPTO_memcmp(rx, expected.data(), 32) == 0, "密码不一致");
    // Do not disclose stable IDs until the password and channel have been verified.
    uint8_t a[96], b[96];
    memcpy(a, self.pub, 32);
    check(ED25519_sign(a + 32, mine.data(), 32, self.priv));
    exchange(ssl, host, a, b, 96);
    check(ED25519_verify(expected.data(), 32, b + 32, b) && memcmp(a, b, 32) != 0, "设备身份验证失败");
    return hex(b, 32);
}
