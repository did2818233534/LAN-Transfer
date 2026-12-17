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
    // Ping extensions are ignored by older clients. Only share addresses observed
    // directly on authenticated sockets. Each side then proves its own code.
    auto &fresh = it->second;
    for (auto &[id, other] : sessions) {
        if (&other == &fresh) continue;
        if (other.link->out.size() < 4194304)
            other.send({{"op","ping"},{"hint",fresh.link->address()}});
        if (fresh.link->out.size() < 4194304)
            fresh.send({{"op","ping"},{"hint",other.link->address()}});
    }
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
    auto candidate = std::make_unique<Link>();
    if (listener->acceptPeer(identity, candidate.get())) {
        joined(std::move(candidate));
    } else if (!listener->warning.empty()) {
        if (sessions.empty()) {
            status = listener->warning;
            dirty = true;
        }
        listener->warning.clear();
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
        if (s.namePending) {
            s.send({{"op","ping"},{"deviceName",store.deviceName(identity.id())}});
            s.namePending=false;
        }
        if (s.avatarPending) {
            s.send({{"op","ping"},{"avatar",store.avatar(identity.id())}});
            s.avatarPending=false;
        }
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
        // Retry interrupted originals once per connection, leaving room for manual downloads.
        if (s.moreImages && s.down.size() < 4) {
            J image = store.nextImage(s.link->peer, s.imageCursor);
            s.moreImages = !image.is_null();
            if (s.moreImages) {
                try { request(s, image); }
                catch (const std::exception &e) { status = e.what(); dirty = true; }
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
    if (op == "ping") {
        if (j.contains("deviceName") && j["deviceName"].is_string() &&
            store.setDeviceName(s.link->peer,str(j,"deviceName"))) dirty=true;
        if (j.contains("avatar") && store.setAvatar(s.link->peer,str(j,"avatar"))) dirty=true;
        if (listener && j.contains("hint") && j["hint"].is_string()) {
            auto now = Clock::now();
            if (now >= s.hintWindow) {
                s.hintWindow = now + std::chrono::seconds(5);
                s.hints = 0;
            }
            if (s.hints < 32) {
                ++s.hints;
                listener->hint(str(j,"hint"));
            }
        }
        return;
    }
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
            S ext = name.substr(name.find_last_of('.') + 1);
            for (auto &c : ext) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
            bool image = !name.empty() && (!thumb.empty() ||
                (name.find('.') != S::npos && (ext == "jpg" || ext == "jpeg" || ext == "png" ||
                 ext == "gif" || ext == "webp" || ext == "bmp" || ext == "heic" || ext == "avif")));
            if (image) s.moreImages = true;
            store.ingest({{"id", id},
                          {"autoImage", image},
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
