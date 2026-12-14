#include "engine.hpp"
#include <algorithm>

void Engine::online() {
    dirty = true;
    status = sessions.empty() ? (listener ? "正在查找设备…" : "已断开")
                              : "已加密连接 · " + std::to_string(sessions.size()) + " 台设备";
}
void Engine::joined(std::unique_ptr<Link> link) {
    auto [it, inserted] = sessions.try_emplace(link->peer);
    if (!inserted) return;
    if (listener && !link->nonce.empty()) listener->connectedTokens.insert(link->nonce);
    it->second.link = std::move(link);
    online();
}
void Engine::pump() {
    for (auto it = sessions.begin(); it != sessions.end();) {
        try {
            poll(it->second);
            ++it;
        } catch (const std::exception &e) {
            if (listener) listener->connectedTokens.erase(it->second.link->nonce);
            it = sessions.erase(it);
            online();
            if (!listener && sessions.empty()) status = e.what();
        }
    }
    if (!listener) return;
    // Continue discovering late joiners while any authenticated channel is live.
    if (!sessions.empty()) listener->deadline = Clock::now() + std::chrono::seconds(90);
    auto candidate = std::make_unique<Link>();
    try {
        if (listener->acceptPeer(identity, candidate.get())) {
            joined(std::move(candidate));
        } else if (!listener->warning.empty() && sessions.empty()) {
            status = std::exchange(listener->warning, S{});
            dirty = true;
        }
    } catch (...) {
        if (sessions.empty()) throw;
        listener->failures = 0;
        listener->retryAfter = Clock::now() + std::chrono::seconds(3);
    }
}
void Engine::poll(Session &s) {
    auto now = Clock::now();
    check(now - s.activity < std::chrono::seconds(60), "连接超时");
    if (now - s.lastPing > std::chrono::seconds(10)) {
        s.send({{"op", "ping"}});
        s.lastPing = now;
    }
    s.link->poll([&](S b) {
        s.activity = Clock::now();
        process(s, b);
    });
    if (s.link->out.size() < 524288) {
        if (s.more) {
            J m = store.next(s.link->peer, s.cursor);
            s.more = !m.is_null();
            if (s.more) {
                J wire = {{"op", "msg"},
                          {"id", str(m, "id")},
                          {"text", str(m, "text")},
                          {"name", str(m, "name")},
                          {"thumb", str(m, "thumb")},
                          {"size", m.value("size", int64_t(0))}};
                s.send(wire);
            }
        }
        nextChunk(s);
    }
    if ((!s.down.empty() || !s.up.empty()) && now - s.progress > std::chrono::milliseconds(300)) {
        s.progress = now;
        dirty = true;
    }
}
void Engine::process(Session &s, const S &data) {
    if (data[0] == '#')
        return chunk(s, data);
    J j = J::parse(data);
    S op = str(j, "op"), id = str(j, "id");
    if (op == "ping")
        return;
    if (op == "get")
        return upload(s, j);
    if (op == "done" || op == "fail" || op == "cancel")
        return finish(s, j);
    check(valid(id));
    if (op == "ack") {
        J m = store.get(id);
        if (!m.is_null() && m.value("pending", false)) {
            if (m.contains("recipients")) {
                auto &targets = m["recipients"];
                if (!targets.value(s.link->peer, false)) return;
                targets[s.link->peer] = false;
                m["pending"] = std::any_of(targets.begin(), targets.end(), [](const J &v) { return v == true; });
            } else {
                if (str(m, "peer") != s.link->peer) return;
                m["pending"] = false;
            }
            store.put(m);
            dirty = true;
        }
    } else if (op == "msg") {
        if (!store.received(s.link->peer, id)) {
            S name = str(j, "name"), text = str(j, "text"), thumb = str(j, "thumb");
            int64_t size = j.at("size");
            check(size >= 0 && name.size() <= 1024 && text.size() <= 65536 && thumb.size() <= 90000);
            check(name.empty() != text.empty() && name.find_first_of("/\\") == S::npos &&
                  name.find('\0') == S::npos);
            store.ingest({{"id", id},
                          {"text", text},
                          {"name", name},
                          {"thumb", thumb},
                          {"size", size},
                          {"peer", s.link->peer},
                          {"time", std::time(nullptr)}});
            dirty = true;
        }
        s.send({{"op", "ack"}, {"id", id}});
    } else
        check(false);
}
