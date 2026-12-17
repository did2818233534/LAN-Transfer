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
    struct Session {
        std::unique_ptr<Link> link;
        std::map<S, std::unique_ptr<Transfer>> down, up;
        int64_t cursor = 0, imageCursor = 0;
        bool moreImages = true;
        bool more = true, avatarPending = true, namePending = true;
        Clock::time_point hintWindow{};
        int hints = 0;
        Clock::time_point progress{}, activity = Clock::now(), lastPing = activity;
        void send(J j) { link->queue(j.dump()); }
    };
    std::map<S, Session> sessions;
    std::unique_ptr<Link> listener;
    uint32_t bindIp;
    std::vector<uint32_t> targets;
    int port, visible = 60;
    bool dirty = true;
    S status = "未连接";
    Clock::time_point cooldown{};
    fs::path path(S id) const {
        check(valid(id));
        return home / "download" / id;
    }
    void online();
    void poll(Session &s);
    void disconnect(S reason);
    void joined(std::unique_ptr<Link> link);
    void post(J m);
    void command(const J &j);
    void pump();
    void process(Session &s, const S &data);
    void request(Session &s, const J &m);
    void upload(Session &s, const J &j);
    void chunk(Session &s, const S &data);
    void finish(Session &s, const J &j);
    void nextChunk(Session &s);
    J snapshot();

  public:
    explicit Engine(fs::path dir, OpenUri opener = {}, int port = 43721, uint32_t bindIp = INADDR_ANY,
                    std::vector<uint32_t> targets = {});
    // One worker owns this object. An empty command advances the I/O loop.
    J call(const J &cmd = J());
};
