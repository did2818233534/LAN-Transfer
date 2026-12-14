#include "adapters/store.hpp"
#include <iostream>
int main() {
    auto root = fs::temp_directory_path() / uid();
    fs::create_directories(root / "sender");
    fs::create_directories(root / "recipient");
    const S x = uid(), y = uid(), z = uid(), a = uid(), b = uid(), c = uid();
    {
        Store s(root / "sender"), r(root / "recipient");
        auto post = [&](S id) { s.put({{"id", id}, {"peer", ""}, {"pending", true}}); };
        post(x);
        post(y);
        int64_t cursor = 0;
        auto first = s.next(b, cursor);
        check(str(first, "id") == x);
        first["pending"] = false;
        s.put(first);
        auto second = s.next(b, cursor);
        check(str(second, "id") == y);
        r.ingest({{"id", y}, {"peer", a}}); // Sender never sees ACK. User then deletes on recipient.
        r.remove(y);
        post(z);
    }
    {
        Store s(root / "sender"), r(root / "recipient");
        int64_t cursor = 0;
        check(s.pending() == 1);
        auto item = s.next(c, cursor);
        check(str(item, "id") == z && s.next(c, cursor).is_null(), "wrong target");
        cursor = 0;
        auto retry = s.next(b, cursor);
        check(str(retry, "id") == y && s.next(b, cursor).is_null(), "lost retry");
        check(r.received(a, y) && r.get(y).is_null(), "deleted message resurrected");
    }
    fs::remove_all(root);
    std::cout << "PASS lost acknowledgement and restart\n";
}
