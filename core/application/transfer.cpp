#include "engine.hpp"
void Engine::request(Session &s, const J &m) {
    check(!s.link->peer.empty() && s.link->peer == str(m, "peer"), "请连接原发送设备");
    if (m.value("mine", false) || str(m, "name").empty() || !str(m, "source").empty())
        return;
    S id = str(m, "id");
    for (auto &[key, f] : s.down)
        if (f->id == id)
            return;
    check(s.down.size() < 32, "同时最多接收 32 个文件");
    auto f = std::make_unique<Transfer>();
    f->id = id;
    f->token = uid();
    f->size = m.at("size");
    check(fs::space(home).available >= uint64_t(f->size), "存储空间不足");
    f->tmp = path(id);
    f->tmp += ".part";
    f->dest.open(f->tmp, std::ios::binary | std::ios::trunc);
    check(bool(f->dest), "无法创建下载文件");
    s.send({{"op", "get"}, {"id", id}, {"token", f->token}});
    S key = f->token;
    s.down.emplace(key, std::move(f));
    dirty = true;
}
void Engine::upload(Session &s, const J &j) {
    S id = str(j, "id"), token = str(j, "token");
    check(valid(token) && valid(id) && !s.up.contains(token));
    try {
        J m = store.get(id);
        check(s.up.size() < 32 && !m.is_null() && m.value("mine", false) &&
              (str(m, "peer") == s.link->peer || (m.contains("recipients") && m["recipients"].contains(s.link->peer))) &&
              !str(m, "name").empty());
        auto f = std::make_unique<Transfer>();
        f->token = token;
        f->id = id;
        f->size = m.at("size");
        S src = str(m, "source");
        if (src.starts_with("content://")) {
#ifndef _WIN32
            check(bool(openUri));
            int fd = openUri(src, f->size);
            check(fd >= 0);
            f->source.reset(fdopen(fd, "rb"));
            if (!f->source)
                close(fd);
#endif
        } else {
            auto p = fs::u8path(src);
            check(fs::is_regular_file(p) && fs::file_size(p) == uint64_t(f->size) &&
                  stamp(p) == m.at("stamp").get<int64_t>());
#ifdef _WIN32
            f->source.reset(_wfopen(p.c_str(), L"rb"));
#else
            f->source.reset(fopen(p.c_str(), "rb"));
#endif
        }
        check(bool(f->source));
        s.up.emplace(token, std::move(f));
        dirty = true;
    } catch (...) {
        s.send({{"op", "fail"}, {"token", token}});
    }
}
void Engine::nextChunk(Session &s) {
    if (s.up.empty())
        return;
    auto &f = *s.up.begin()->second;
    S data = "#" + f.token;
    uint64_t offset = f.pos;
    for (int i = 7; i >= 0; i--)
        data.push_back(char(offset >> (8 * i)));
    data.resize(41 + 262144);
    auto n = fread(data.data() + 41, 1, 262144, f.source.get());
    if (n && int64_t(n) <= f.size - f.pos) {
        SHA256_Update(&f.hash, data.data() + 41, n);
        f.pos += n;
        data.resize(n + 41);
        s.link->queue(std::move(data));
        return;
    }
    bool ok = !n && f.pos == f.size && !ferror(f.source.get());
    s.send({{"op", ok ? "done" : "fail"}, {"token", f.token}, {"hash", digest(f.hash)}});
    s.up.erase(s.up.begin());
    dirty = true;
}
void Engine::chunk(Session &s, const S &b) {
    check(b.size() > 41 && b.size() <= 262144 + 41);
    S token = b.substr(1, 32);
    if (!s.down.contains(token))
        return;
    auto &f = *s.down.at(token);
    uint64_t offset = 0;
    for (int i = 33; i < 41; i++)
        offset = (offset << 8) | uint8_t(b[i]);
    auto n = b.size() - 41;
    check(offset == uint64_t(f.pos) && int64_t(n) <= f.size - f.pos);
    f.dest.write(b.data() + 41, n);
    if (!f.dest) {
        s.send({{"op", "cancel"}, {"token", token}});
        s.down.erase(token);
        dirty = true;
        status = "写入失败，请检查存储空间";
        return;
    }
    SHA256_Update(&f.hash, b.data() + 41, n);
    f.pos += n;
}
void Engine::finish(Session &s, const J &j) {
    S token = str(j, "token");
    check(valid(token));
    dirty = true;
    if (str(j, "op") == "cancel")
        s.up.erase(token);
    if (!s.down.contains(token))
        return;
    auto f = std::move(s.down.at(token));
    s.down.erase(token);
    f->dest.close();
    if (str(j, "op") != "done" || f->pos != f->size || !f->dest || digest(f->hash) != str(j, "hash")) {
        status = "接收未完成 · 请检查原件或重试";
        return;
    }
    auto target = path(f->id);
    fs::rename(f->tmp, target);
    f->tmp.clear();
    J m = store.get(f->id);
    m.erase("autoImage");
    m["source"] = utf(target);
    m["stamp"] = stamp(target);
    store.put(m);
    status = "已接收 · " + str(m, "name");
}
