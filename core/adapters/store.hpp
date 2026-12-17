#pragma once
#include "../domain/types.hpp"
#include <sqlite3.h>
class Store {
    sqlite3 *db = nullptr;
    J query(const S &sql, std::initializer_list<S> args = {});

  public:
    explicit Store(fs::path root);
    ~Store() { sqlite3_close(db); }
    S deviceName(const S &peer);
    bool setDeviceName(const S &peer, const S &value);
    S avatar(const S &peer);
    bool setAvatar(const S &peer, const S &value);
    J get(const S &id);
    void put(const J &m);
    void remove(const S &id);
    J history(int n);
    int pending();
    J nextImage(const S &peer, int64_t &cursor);
    J next(const S &peer, int64_t &cursor);
    bool received(const S &peer, const S &id);
    void ingest(const J &m);
};
