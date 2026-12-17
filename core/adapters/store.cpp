#include "store.hpp"
Store::Store(fs::path root) {
    check(sqlite3_open(utf(root / "messages.db").c_str(), &db) == SQLITE_OK, "无法打开数据库");
    sqlite3_busy_timeout(db, 2000);
    query("PRAGMA journal_mode=WAL");
    query("CREATE TABLE IF NOT EXISTS history(seq INTEGER PRIMARY KEY AUTOINCREMENT,id TEXT UNIQUE,peer "
          "TEXT,pending INTEGER,body TEXT)");
    query("CREATE INDEX IF NOT EXISTS outbox ON history(pending,peer,seq)");
    query("CREATE TABLE IF NOT EXISTS device_names(peer TEXT PRIMARY KEY,value TEXT NOT NULL)");
    query("CREATE TABLE IF NOT EXISTS avatars(peer TEXT PRIMARY KEY,value TEXT NOT NULL)");
    query("CREATE TABLE IF NOT EXISTS seen(peer TEXT,id TEXT,PRIMARY KEY(peer,id))");
}
J Store::query(const S &sql, std::initializer_list<S> args) {
    sqlite3_stmt *raw = nullptr;
    check(sqlite3_prepare_v2(db, sql.c_str(), -1, &raw, nullptr) == SQLITE_OK, sqlite3_errmsg(db));
    std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)> st(raw, sqlite3_finalize);
    int i = 1;
    for (auto &s : args)
        check(sqlite3_bind_text(raw, i++, s.data(), s.size(), SQLITE_TRANSIENT) == SQLITE_OK);
    J rows = J::array();
    int code;
    while ((code = sqlite3_step(raw)) == SQLITE_ROW) {
        J row = J::array();
        for (int j = 0; j < sqlite3_column_count(raw); j++)
            row.push_back((const char *)sqlite3_column_text(raw, j));
        rows.push_back(row);
    }
    check(code == SQLITE_DONE, sqlite3_errmsg(db));
    return rows;
}
S Store::deviceName(const S &peer) {
    auto rows=query("SELECT value FROM device_names WHERE peer=?", {peer});
    return rows.empty() ? S() : rows[0][0].get<S>();
}
bool Store::setDeviceName(const S &peer, const S &value) {
    if (value.size()>128) return false;
    int count=0;
    for (unsigned char c:value) {
        if (c<32 || c==127) return false;
        if ((c & 0xc0)!=0x80 && ++count>32) return false;
    }
    if (deviceName(peer)==value) return false;
    if (value.empty()) query("DELETE FROM device_names WHERE peer=?", {peer});
    else query("INSERT OR REPLACE INTO device_names(peer,value) VALUES(?,?)", {peer,value});
    return true;
}
S Store::avatar(const S &peer) {
    auto rows = query("SELECT value FROM avatars WHERE peer=?", {peer});
    if (!rows.empty()) return rows[0][0].get<S>();
    // The public identity is random and stable across restarts.
    return std::to_string(peer.empty() ? 0 : S("0123456789abcdef").find(peer.front()) % 6);
}
bool Store::setAvatar(const S &peer, const S &value) {
    bool preset = value.size()==1 && value[0]>='0' && value[0]<='5';
    bool jpeg = value.starts_with("/9j/") && value.size()<=32768 && value.size()%4==0 &&
        value.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/=")==S::npos;
    check(preset || jpeg, "头像格式无效");
    if (avatar(peer)==value) return false;
    query("INSERT OR REPLACE INTO avatars(peer,value) VALUES(?,?)", {peer,value});
    return true;
}
void Store::put(const J &m) {
    query("INSERT INTO history(id,peer,pending,body) VALUES(?,?,?,?) ON CONFLICT(id) DO UPDATE SET "
          "peer=excluded.peer,pending=excluded.pending,body=excluded.body",
          {str(m, "id"), str(m, "peer"), m.value("pending", false) ? "1" : "0", m.dump()});
}
J Store::get(const S &id) {
    auto r = query("SELECT body FROM history WHERE id=?", {id});
    return r.empty() ? J() : J::parse(r[0][0].get<S>());
}
void Store::remove(const S &id) { query("DELETE FROM history WHERE id=?", {id}); }
J Store::history(int n) {
    auto r = query("SELECT body FROM history ORDER BY seq DESC LIMIT ?", {std::to_string(n)});
    J rows = J::array();
    for (auto it = r.rbegin(); it != r.rend(); ++it)
        rows.push_back(J::parse((*it)[0].get<S>()));
    return rows;
}
int Store::pending() {
    return std::stoi(query("SELECT count(*) FROM history WHERE pending=1 AND peer=''")[0][0].get<S>());
}
J Store::nextImage(const S &peer, int64_t &cursor) {
    auto r = query("SELECT seq,body FROM history WHERE peer=? AND seq>? AND "
                   "json_extract(body,'$.autoImage')=1 ORDER BY seq LIMIT 1",
                   {peer, std::to_string(cursor)});
    if (r.empty()) return {};
    cursor = std::stoll(r[0][0].get<S>());
    return J::parse(r[0][1].get<S>());
}
J Store::next(const S &peer, int64_t &cursor) {
    auto r = query(
        "SELECT seq,body FROM history WHERE pending=1 AND (peer IN ('',?) OR (peer='*' AND "
        "json_extract(body, '$.recipients.' || ?)=1)) AND seq>? ORDER BY seq LIMIT 1",
        {peer, peer, std::to_string(cursor)});
    if (r.empty())
        return {};
    cursor = std::stoll(r[0][0].get<S>());
    J m = J::parse(r[0][1].get<S>());
    if (str(m, "peer").empty()) {
        m["peer"] = peer;
        put(m);
    }
    return m;
}
bool Store::received(const S &peer, const S &id) {
    return !query("SELECT 1 FROM seen WHERE peer=? AND id=?", {peer, id}).empty();
}
void Store::ingest(const J &m) {
    query("BEGIN IMMEDIATE");
    try {
        check(get(str(m, "id")).is_null(), "消息标识冲突");
        query("INSERT INTO seen VALUES(?,?)", {str(m, "peer"), str(m, "id")});
        put(m);
        query("COMMIT");
    } catch (...) {
        query("ROLLBACK");
        throw;
    }
}
