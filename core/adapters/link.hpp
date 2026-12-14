#pragma once
#include "auth.hpp"
#include <set>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using Fd = SOCKET;
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>
using Fd = int;
#endif
struct Link {
    Fd fd = -1, discovery = -1;
    bssl::UniquePtr<SSL> ssl;
    S pass, peer, in, out;
    bool waiting = false;
    size_t cursor = 0;
    S nonce, warning;
    std::set<S> connectedTokens;
    Clock::time_point nextProbe{}, deadline{}, retryAfter{};
    unsigned failures = 0;
    std::vector<uint32_t> targets;
    uint32_t bindIp = INADDR_ANY;
    void dial(sockaddr_in addr, const Identity &self);
    bool discover(const Identity &self, Link *result);
    void adopt(Link &candidate);
    ~Link();
    void start(S ip, S password, const Identity &self, int port);
    bool acceptPeer(const Identity &self, Link *result = nullptr);
    void handshake(bool host, const Identity &self);
    void queue(S payload);
    void poll(std::function<void(S)> receive);
};
