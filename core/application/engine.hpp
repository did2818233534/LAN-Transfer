#pragma once
#include "adapters/link.hpp"
#include "adapters/store.hpp"
using OpenUri = std::function<int(const S &, int64_t)>;
struct Transfer {
    S id, token;
    fs::path tmp;
    int64_t size = 0, pos = 0;
    SHA256_CTX hash;
    std::ofstream dest;
    std::unique_ptr<FILE, decltype(&fclose)> source{nullptr, fclose};
    Transfer() { SHA256_Init(&hash); }
    ~Transfer() {
        if (!tmp.empty()) {
            dest.close();
            std::error_code ec;
            fs::remove(tmp, ec);
        }
    }
};
class Engine {
    fs::path home;
    Identity identity;
    Store store;
    OpenUri openUri;
    std::unique_ptr<Link> link;
    std::map<S, std::unique_ptr<Transfer>> down, up;
    int port, visible = 60;
    int64_t cursor = 0;
    bool dirty = true, more = true;
    S status = "离线 · 可发送到本机";
    Clock::time_point progress{}, activity{}, lastPing{}, cooldown{};
    fs::path path(S id) const {
        check(valid(id));
        return home / "download" / id;
    }
    S peer() const { return link ? link->peer : ""; }
    void disconnect(S reason);
    void joined();
    void post(J m);
    void command(const J &j);
    void pump();
    void process(const S &data);
    void request(const J &m);
    void upload(const J &j);
    void chunk(const S &data);
    void finish(const J &j);
    void nextChunk();
    void send(J j) { link->queue(j.dump()); }
    J snapshot();

  public:
    explicit Engine(fs::path dir, OpenUri opener = {}, int port = 43721);
    // One worker owns this object. An empty command advances the I/O loop.
    J call(const J &cmd = J());
};
