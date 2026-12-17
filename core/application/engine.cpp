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
Engine::Engine(fs::path dir, OpenUri opener, int p, uint32_t addr, std::vector<uint32_t> probes)
    : home(prepare(dir)), identity(home), store(home), openUri(opener), bindIp(addr), targets(std::move(probes)), port(p) {}
void Engine::disconnect(S reason) {
    sessions.clear();
    listener.reset();
    dirty = true;
    status = reason;
}
void Engine::post(J m) {
    S id = uid();
    m["id"] = id;
    m.erase("recipients");
    m["peer"] = sessions.empty() ? "" : sessions.begin()->first;
    if (sessions.size() > 1) {
        m["peer"] = "*";
        for (auto &[id, session] : sessions)
            m["recipients"][id] = true;
    }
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
    dirty = true;
    for (auto &[_, session] : sessions) session.more = true;
}
void Engine::command(const J &j) {
    S op = str(j, "op"), id = str(j, "id");
    if (op == "deviceName") {
        if (store.setDeviceName(identity.id(),str(j,"value"))) {
            for (auto &[_,s] : sessions) s.namePending=true;
            dirty=true;
        }
    } else if (op == "avatar") {
        if (store.setAvatar(identity.id(),str(j,"value"))) {
            for (auto &[_,s] : sessions) s.avatarPending=true;
            dirty=true;
        }
    } else if (op == "pair") {
        check(Clock::now() >= cooldown, "请稍后再试");
        disconnect("正在查找设备…");
        auto link = std::make_unique<Link>();
        link->bindIp = bindIp;
        link->targets = targets;
        try {
            link->start(str(j, "ip"), str(j, "password"), identity, port);
            if (link->waiting) listener = std::move(link);
            else joined(std::move(link));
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
        if (op == "get") {
            auto it = sessions.find(str(m, "peer"));
            check(it != sessions.end(), "请连接原发送设备");
            request(it->second, m);
        } else if (op == "forward") {
            check(!sessions.empty(), "请先配对");
            check(!m.value("pending", false), "消息仍在发送");
            check(str(m, "name").empty() || !str(m, "source").empty(), "请先接收文件");
            post(m);
        } else if (op == "cancel" || op == "delete") {
            for (auto &[_, session] : sessions) {
                for (auto *table : {&session.down, &session.up}) {
                    for (auto it = table->begin(); it != table->end();) {
                        if (it->second->id != id) {
                            ++it;
                            continue;
                        }
                        session.send({{"op", "cancel"}, {"token", it->first}});
                        it = table->erase(it);
                    }
                }
            }
            if (op == "cancel" && m.erase("autoImage")) store.put(m);
            if (op == "delete") {
                store.remove(id);
                fs::remove(path(id));
            }
            dirty = true;
        }
    }
}
J Engine::snapshot() {
    J rows = store.history(visible);
    J avatars = J::object(), names = J::object();
    for (auto &m : rows) {
        if (!m.value("mine",false)) {
            auto peer = str(m,"peer");
            if (!names.contains(peer)) names[peer]=store.deviceName(peer);
            if (!avatars.contains(peer)) avatars[peer]=store.avatar(peer);
        }
        for (auto &[key, session] : sessions) {
            for (auto *tab : {&session.down, &session.up}) {
                for (auto &[_, p] : *tab) {
                    if (p->id != str(m, "id")) continue;
                    int percent = int(100.0 * p->pos / std::max<int64_t>(1, p->size));
                    m["progress"] = std::min(m.value("progress", 100), percent);
                }
            }
        }
    }
    return {{"rows", rows}, {"avatars",avatars}, {"avatar",store.avatar(identity.id())},
            {"names",names},{"deviceName",store.deviceName(identity.id())},
            {"status", status},
            {"peer", sessions.empty() ? "" : sessions.begin()->first},
            {"online", sessions.size()},
            {"me", identity.id()},
            {"pending", store.pending()},
            {"active", bool(listener) || !sessions.empty()},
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
        if (sessions.empty())
            cooldown = Clock::now() + std::chrono::seconds(2);
        disconnect(e.what());
    }
    if (!dirty)
        return {};
    dirty = false;
    return snapshot();
}
