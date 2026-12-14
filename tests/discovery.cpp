#include "adapters/link.hpp"
#include <future>
#include <iostream>
#include <thread>
static bool drive(Link &l, const Identity &self) {
    auto end = Clock::now() + std::chrono::seconds(5);
    while (Clock::now() < end) {
        if (l.acceptPeer(self))
            return true;
        if (!l.warning.empty())
            return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return false;
}
int main() {
    auto root = fs::temp_directory_path() / uid();
    fs::create_directories(root / "a");
    fs::create_directories(root / "b");
    Identity a(root / "a"), b(root / "b");
    for (int i = 0; i < 3; i++) {
        Link x, y;
        x.bindIp = htonl(0x7f000001);
        y.bindIp = htonl(0x7f000002);
        x.targets = {x.bindIp, y.bindIp};
        y.targets = {y.bindIp};
        x.start("", "test-pass", a, 43721);
        x.nonce = S(32, i == 1 ? 'f' : '0');
        check(!x.acceptPeer(a) && !x.acceptPeer(a) && x.peer.empty(), "self");
        check(x.nextProbe - Clock::now() <= std::chrono::seconds(1), "initial fast discovery");
        x.fastUntil = x.nextProbe = Clock::time_point{};
        check(!x.acceptPeer(a) && x.nextProbe - Clock::now() > std::chrono::seconds(9), "idle cadence");
        x.nextProbe = Clock::time_point{};
        y.start("", i == 2 ? "mismatch" : "test-pass", b, 43721);
        y.nonce = S(32, 'a');
        auto first = std::async(std::launch::async, [&] { return drive(x, a); });
        bool second = drive(y, b);
        check(first.get() == (i != 2) && second == (i != 2), "unexpected result " + x.warning + y.warning);
        if (i == 2)
            check(x.peer.empty() && y.peer.empty(), "bad password");
        else
            check(x.peer == b.id() && y.peer == a.id(), "wrong peer");
    }
    fs::remove_all(root);
    std::cout << "PASS automatic pairing, self exclusion, one-way discovery, both roles, wrong password\n";
}
