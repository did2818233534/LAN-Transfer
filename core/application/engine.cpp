#include "engine.hpp"
static fs::path prepare(fs::path dir) {
    fs::create_directories(dir / "download");
#ifndef _WIN32
    fs::permissions(dir, fs::perms::owner_all, fs::perm_options::replace);
#endif
    for (auto &p : fs::directory_iterator(dir / "download"))
        if (p.path().extension() == ".part")
            fs::remove(p.path());
    return dir;
}
Engine::Engine(fs::path dir, OpenUri opener, int p)
    : home(prepare(dir)), identity(home), store(home), openUri(opener), port(p) {}
void Engine::disconnect(S reason) {
    up.clear();
    down.clear();
    link.reset();
    dirty = true;
    status = reason;
}
void Engine::joined() {
    cursor = 0;
    more = true;
    dirty = true;
    status = "已加密连接 · " + peer().substr(0, 8);
    activity = lastPing = Clock::now();
}
void Engine::post(J m) {
    S id = uid();
    m["id"] = id;
    m["peer"] = peer();
    m["pending"] = true;
    m["mine"] = true;
    m["time"] = std::time(nullptr);
    if (!str(m, "name").empty()) {
        S src = str(m, "source");
        int64_t size = m.at("size");
        check(size >= 0 && str(m, "name").size() <= 1024);
        check(str(m, "thumb").size() <= 90000);
        if (size <= limit) {
            auto file = fs::u8path(src);
            check(fs::is_regular_file(file) && fs::file_size(file) == uint64_t(size), "源文件不可用");
            fs::copy_file(file, path(id));
            m["source"] = utf(path(id));
        } else if (src.starts_with("content://")) {
            check(bool(openUri), "缺少访问权限");
        } else {
            auto file = fs::canonical(fs::u8path(src));
            check(fs::is_regular_file(file) && fs::file_size(file) == uint64_t(size));
#ifndef _WIN32
            fs::create_symlink(file, path(id));
            m["source"] = utf(path(id));
#else
            std::error_code ec;
            fs::create_symlink(file, path(id), ec);
            m["source"] = utf(ec ? file : path(id));
#endif
        }
        if (!src.starts_with("content://"))
            m["stamp"] = stamp(fs::u8path(str(m, "source")));
    } else
        check(!str(m, "text").empty() && str(m, "text").size() <= 65536, "文本不能为空或超过 64 KiB");
    try {
        store.put(m);
    } catch (...) {
        fs::remove(path(id));
        throw;
    }
    dirty = more = true;
}
void Engine::command(const J &j) {
    S op = str(j, "op"), id = str(j, "id");
    if (op == "pair") {
        check(Clock::now() >= cooldown, "请稍后再试");
        disconnect("正在自动查找 · 请在另一台设备输入相同密码");
        link = std::make_unique<Link>();
        try {
            link->start(str(j, "ip"), str(j, "password"), identity, port);
            if (!peer().empty())
                joined();
        } catch (...) {
            link.reset();
            cooldown = Clock::now() + std::chrono::seconds(2);
            throw;
        }
    } else if (op == "stop")
        disconnect("已断开");
    else if (op == "post")
        post(j);
    else if (op == "older") {
        visible += 60;
        dirty = true;
    } else if (op == "refresh")
        dirty = true;
    else {
        check(valid(id));
        J m = store.get(id);
        check(!m.is_null(), "消息已删除");
        if (op == "get")
            request(m);
        else if (op == "forward") {
            check(!peer().empty(), "请先配对");
            check(!m.value("pending", false), "消息仍在发送");
            check(str(m, "name").empty() || !str(m, "source").empty(), "请先接收文件");
            post(m);
        } else if (op == "cancel" || op == "delete") {
            for (auto *table : {&down, &up})
                for (auto it = table->begin(); it != table->end();) {
                    if (it->second->id != id) {
                        ++it;
                        continue;
                    }
                    send({{"op", "cancel"}, {"token", it->first}});
                    it = table->erase(it);
                }
            if (op == "delete") {
                store.remove(id);
                fs::remove(path(id));
            }
            dirty = true;
        }
    }
}
void Engine::pump() {
    if (!link)
        return;
    if (link->waiting) {
        if (link->acceptPeer(identity))
            joined();
        else if (!link->warning.empty()) {
            status = std::exchange(link->warning, S{});
            dirty = true;
        }
        return;
    }
    auto now = Clock::now();
    check(now - activity < std::chrono::seconds(60), "连接超时");
    if (now - lastPing > std::chrono::seconds(10)) {
        send({{"op", "ping"}});
        lastPing = now;
    }
    link->poll([&](S b) {
        activity = Clock::now();
        process(b);
    });
    if (link->out.size() < 524288) {
        if (more) {
            J m = store.next(peer(), cursor);
            more = !m.is_null();
            if (more) {
                J wire = {{"op", "msg"},
                          {"id", str(m, "id")},
                          {"text", str(m, "text")},
                          {"name", str(m, "name")},
                          {"thumb", str(m, "thumb")},
                          {"size", m.value("size", int64_t(0))}};
                send(wire);
            }
        }
        nextChunk();
    }
    if ((!down.empty() || !up.empty()) && now - progress > std::chrono::milliseconds(300)) {
        progress = now;
        dirty = true;
    }
}
void Engine::process(const S &data) {
    if (data[0] == '#')
        return chunk(data);
    J j = J::parse(data);
    S op = str(j, "op"), id = str(j, "id");
    if (op == "ping")
        return;
    if (op == "get")
        return upload(j);
    if (op == "done" || op == "fail" || op == "cancel")
        return finish(j);
    check(valid(id));
    if (op == "ack") {
        J m = store.get(id);
        if (!m.is_null() && m.value("pending", false) && str(m, "peer") == peer()) {
            m["pending"] = false;
            store.put(m);
            dirty = true;
        }
    } else if (op == "msg") {
        if (!store.received(peer(), id)) {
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
                          {"peer", peer()},
                          {"time", std::time(nullptr)}});
            dirty = true;
        }
        send({{"op", "ack"}, {"id", id}});
    } else
        check(false);
}
J Engine::snapshot() {
    J rows = store.history(visible);
    for (auto &m : rows) {
        for (auto *tab : {&down, &up})
            for (auto &[_, p] : *tab)
                if (p->id == str(m, "id"))
                    m["progress"] = int(100.0 * p->pos / std::max<int64_t>(1, p->size));
    }
    return {{"rows", rows},
            {"status", status},
            {"peer", peer()},
            {"me", identity.id()},
            {"pending", store.pending()},
            {"active", bool(link)},
            {"older", rows.size() == size_t(visible)}};
}
J Engine::call(const J &cmd) {
    try {
        if (!cmd.is_null())
            command(cmd);
    } catch (std::exception &e) {
        status = e.what();
        dirty = true;
    }
    try {
        pump();
    } catch (std::exception &e) {
        if (peer().empty())
            cooldown = Clock::now() + std::chrono::seconds(2);
        disconnect(e.what());
    }
    if (!dirty)
        return {};
    dirty = false;
    return snapshot();
}
