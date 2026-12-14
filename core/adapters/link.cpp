#include "link.hpp"
#include "discovery.hpp"
#include <openssl/err.h>
#include <openssl/mem.h>
#ifndef _WIN32
#include <signal.h>
#endif
static void shut(Fd f) {
#ifdef _WIN32
    closesocket(f);
#else
    close(f);
#endif
}
static void mode(Fd f, bool async) {
#ifdef _WIN32
    u_long v = async;
    ioctlsocket(f, FIONBIO, &v);
#else
    int flags = fcntl(f, F_GETFL, 0);
    check(fcntl(f, F_SETFL, async ? flags | O_NONBLOCK : flags & ~O_NONBLOCK) == 0);
#endif
}
static bool local(in_addr a) {
    uint32_t v = ntohl(a.s_addr);
    return (v >> 24) == 10 || (v >> 24) == 127 || (v >> 20) == 0xac1 || (v >> 16) == 0xc0a8;
}
Link::~Link() {
    OPENSSL_cleanse(pass.data(), pass.size());
    ssl.reset();
    if (discovery != Fd(-1))
        shut(discovery);
    if (fd != Fd(-1))
        shut(fd);
}
void Link::start(S ip, S password, const Identity &self, int port) {
#ifdef _WIN32
    static WSADATA data;
    static int rc = WSAStartup(MAKEWORD(2, 2), &data);
    check(!rc);
#else
    signal(SIGPIPE, SIG_IGN);
#endif
    check(password.size() >= 8 && password.size() <= 128, "请使用 8 至 128 字节的配对密码");
    pass = std::move(password);
    fd = socket(AF_INET, SOCK_STREAM, 0);
    check(fd != Fd(-1), "创建连接失败");
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = bindIp;
    mode(fd, true);
    if (ip.empty()) {
        int one = 1;
#ifndef _WIN32
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
#endif
        check(!bind(fd, (sockaddr *)&addr, sizeof addr) && !listen(fd, 16), "端口已占用");
        waiting = true;
        if (port == 43721) {
            discovery = socket(AF_INET, SOCK_DGRAM, 0);
            addr.sin_port = htons(43722);
            int allow = 1;
            check(discovery != Fd(-1) &&
                      !setsockopt(discovery, SOL_SOCKET, SO_BROADCAST, (char *)&allow, sizeof allow) &&
                      !bind(discovery, (sockaddr *)&addr, sizeof addr),
                  "无法打开自动发现端口 43722");
            mode(discovery, true);
            nonce = uid();
            dynamicTargets = targets.empty();
            fastUntil = Clock::now() + std::chrono::seconds(15);
        }
    } else {
        check(inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) == 1 && local(addr.sin_addr),
              "请输入局域网 IPv4 地址");
        dial(addr, self);
    }
}
void Link::dial(sockaddr_in addr, const Identity &self) {
    if (connect(fd, (sockaddr *)&addr, sizeof addr)) {
#ifndef _WIN32
        check(fd < FD_SETSIZE, "文件句柄不足");
#endif
        fd_set set;
        FD_ZERO(&set);
        FD_SET(fd, &set);
        timeval t{6, 0};
        check(select(int(fd) + 1, nullptr, &set, nullptr, &t) > 0, "连接超时");
    }
    handshake(false, self);
}
void Link::adopt(Link &candidate) {
    if (fd != Fd(-1))
        shut(fd);
    if (discovery != Fd(-1))
        shut(discovery);
    discovery = -1;
    fd = std::exchange(candidate.fd, Fd(-1));
    ssl = std::move(candidate.ssl);
    peer = std::move(candidate.peer);
    OPENSSL_cleanse(pass.data(), pass.size());
    pass.clear();
    waiting = false;
}

#ifdef _WIN32
using AddrLen = int;
#else
using AddrLen = socklen_t;
#endif

S Link::address() const {
    sockaddr_in remote{};
    AddrLen n = sizeof remote;
    char ip[INET_ADDRSTRLEN]{};
    if (getpeername(fd, (sockaddr *)&remote, &n) || !local(remote.sin_addr) ||
        !inet_ntop(AF_INET, &remote.sin_addr, ip, sizeof ip))
        return {};
    return ip;
}
void Link::probe(uint32_t ip) {
    sockaddr_in dest{};
    dest.sin_family = AF_INET;
    dest.sin_port = htons(43722);
    dest.sin_addr.s_addr = ip;
    S packet = "Near2?" + nonce;
    sendto(discovery, packet.data(), packet.size(), 0, (sockaddr *)&dest, sizeof dest);
}
void Link::hint(const S &ip) {
    in_addr addr{};
    if (discovery == Fd(-1) || ip.size() >= INET_ADDRSTRLEN ||
        inet_pton(AF_INET, ip.c_str(), &addr) != 1 || !local(addr))
        return;
    if ((ntohl(addr.s_addr) >> 24) == 127 && (ntohl(bindIp) >> 24) != 127)
        return;
    // Treat a hint as a reason to send a discovery packet, never as authentication.
    probe(addr.s_addr);
}
bool Link::discover(const Identity &self, Link *result) {
    auto now = Clock::now();
    if (now >= nextProbe) {
        if (dynamicTargets && now >= refreshAt) {
            targets = destinations();
            refreshAt = now + std::chrono::seconds(5);
        }
        std::erase_if(backoff, [now](auto &entry) { return entry.second <= now; });
        for (auto ip : targets) probe(ip);
        nextProbe = now + std::chrono::seconds(now < fastUntil ? 1 : 10);
    }
    for (int i = 0; i < 12; ++i) {
        sockaddr_in from{};
        AddrLen n = sizeof from;
        char data[64];
        int count = recvfrom(discovery, data, sizeof data, 0, (sockaddr *)&from, &n);
        if (count < 0)
            break;
        if (count != 38 || !local(from.sin_addr) || from.sin_port != htons(43722))
            continue;
        S token(data + 6, 32);
        if (!valid(token) || token == nonce)
            continue;
        if (memcmp(data, "Near2?", 6) == 0) {
            // A unicast reply allows asymmetric networks to complete discovery.
            S reply = "Near2!" + nonce;
            sendto(discovery, reply.data(), reply.size(), 0, (sockaddr *)&from, n);
        } else if (memcmp(data, "Near2!", 6) != 0)
            continue;
        if (nonce > token || connectedTokens.contains(token) || backoff.contains(from.sin_addr.s_addr))
            continue;
        Link candidate;
        candidate.pass = pass;
        candidate.fd = socket(AF_INET, SOCK_STREAM, 0);
        check(candidate.fd != Fd(-1), "无法建立连接");
        mode(candidate.fd, true);
        if (bindIp != INADDR_ANY) {
            sockaddr_in src{};
            src.sin_family = AF_INET;
            src.sin_addr.s_addr = bindIp;
            check(bind(candidate.fd, (sockaddr *)&src, sizeof src) == 0);
        }
        from.sin_port = htons(43721);
        try {
            candidate.dial(from, self);
        } catch (...) {
            backoff[from.sin_addr.s_addr] = Clock::now() + std::chrono::seconds(3);
            throw;
        }
        if (result) result->nonce = token;
        (result ? result : this)->adopt(candidate);
        return true;
    }
    return false;
}
bool Link::acceptPeer(const Identity &self, Link *result) {
    if (!waiting)
        return false;
    bool automatic = discovery != Fd(-1);
    try {
        sockaddr_in addr{};
        AddrLen n = sizeof addr;
        Link candidate;
        candidate.fd = accept(fd, (sockaddr *)&addr, &n);
        if (candidate.fd == Fd(-1))
            return automatic && discover(self, result);
        if (!local(addr.sin_addr) || backoff.contains(addr.sin_addr.s_addr))
            return false;
        candidate.pass = pass;
        try {
            candidate.handshake(true, self);
        } catch (...) {
            backoff[addr.sin_addr.s_addr] = Clock::now() + std::chrono::seconds(3);
            throw;
        }
        (result ? result : this)->adopt(candidate);
        return true;
    } catch (const std::exception &e) {
        if (!automatic)
            throw;
        warning = S(e.what()) + " · 继续查找";
        return false;
    }
}
void Link::handshake(bool host, const Identity &self) {
    mode(fd, false);
#ifdef _WIN32
    DWORD t = 7000;
#else
    timeval t{7, 0};
#endif
    for (auto opt : {SO_RCVTIMEO, SO_SNDTIMEO})
        check(!setsockopt(fd, SOL_SOCKET, opt, (const char *)&t, sizeof t));
    bssl::UniquePtr<SSL_CTX> ctx(SSL_CTX_new(TLS_method()));
    check(ctx && SSL_CTX_set_min_proto_version(ctx.get(), TLS1_3_VERSION));
    uint16_t sig = SSL_SIGN_ED25519;
    check(SSL_CTX_set_verify_algorithm_prefs(ctx.get(), &sig, 1) &&
          SSL_CTX_set_signing_algorithm_prefs(ctx.get(), &sig, 1));
    if (host)
        certificate(ctx.get());
    ssl.reset(SSL_new(ctx.get()));
    check(ssl && SSL_set_fd(ssl.get(), int(fd)));
    if ((host ? SSL_accept(ssl.get()) : SSL_connect(ssl.get())) != 1) {
        ERR_print_errors_fp(stderr);
        check(false, "TLS 连接失败，请检查 IP 与等待设备");
    }
    peer = authenticate(ssl.get(), host, pass, self);
    OPENSSL_cleanse(pass.data(), pass.size());
    pass.clear();
    mode(fd, true);
    SSL_set_mode(ssl.get(), SSL_MODE_ENABLE_PARTIAL_WRITE | SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER);
}
void Link::queue(S p) {
    check(p.size() <= 300000 && out.size() < 8388608, "发送队列已满");
    uint32_t size = htonl(p.size());
    out.append((char *)&size, 4);
    out += p;
}
void Link::poll(std::function<void(S)> receive) {
    auto blocked = [&](int n) {
        if (n > 0)
            return false;
        int e = SSL_get_error(ssl.get(), n);
        check(e == SSL_ERROR_WANT_READ || e == SSL_ERROR_WANT_WRITE, "对端已断开");
        return true;
    };
    for (int i = 0; i < 64 && !out.empty(); i++) {
        ERR_clear_error();
        int n = SSL_write(ssl.get(), out.data() + cursor, std::min<size_t>(16384, out.size() - cursor));
        if (blocked(n))
            break;
        cursor += n;
        if (cursor == out.size()) {
            cursor = 0;
            out.clear();
        }
    }
    char buf[16384];
    for (int i = 0; i < 64; i++) {
        ERR_clear_error();
        int n = SSL_read(ssl.get(), buf, sizeof buf);
        if (blocked(n))
            break;
        in.append(buf, n);
        while (in.size() >= 4) {
            uint32_t len;
            memcpy(&len, in.data(), 4);
            len = ntohl(len);
            check(len && len <= 300000, "帧长度异常");
            if (in.size() < len + 4)
                break;
            S body = in.substr(4, len);
            in.erase(0, len + 4);
            receive(std::move(body));
        }
    }
}
