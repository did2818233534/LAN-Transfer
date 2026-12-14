#pragma once
#include <chrono>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <json.hpp>
#include <memory>
#include <openssl/rand.h>
#include <openssl/sha.h>
using J = nlohmann::json;
using S = std::string;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
constexpr int64_t limit = 100LL * 1024 * 1024;
inline void check(bool good, const S &msg = "数据格式错误") {
    if (!good)
        throw std::runtime_error(msg);
}
inline S hex(const uint8_t *data, size_t n) {
    S out;
    for (size_t i = 0; i < n; i++) {
        out += "0123456789abcdef"[data[i] >> 4];
        out += "0123456789abcdef"[data[i] & 15];
    }
    return out;
}
inline S uid() {
    uint8_t b[16];
    RAND_bytes(b, 16);
    return hex(b, 16);
}
inline bool valid(const S &id) {
    return id.size() == 32 && id.find_first_not_of("0123456789abcdef") == S::npos;
}
inline S str(const J &j, const char *k) { return j.value(k, ""); }
inline auto bytes(const S &s) { return reinterpret_cast<const uint8_t *>(s.data()); }
inline S utf(const fs::path &p) {
    auto u = p.u8string();
    return {u.begin(), u.end()};
}
inline int64_t stamp(const fs::path &p) { return fs::last_write_time(p).time_since_epoch().count(); }
inline S digest(SHA256_CTX ctx) {
    uint8_t h[32];
    SHA256_Final(h, &ctx);
    return hex(h, 32);
}
