#include "adapters/link.hpp"
#include <future>
#include <iostream>
#include <thread>
int main() {
    auto dir = fs::temp_directory_path() / uid();
    fs::create_directories(dir / "a");
    fs::create_directories(dir / "b");
    Identity a(dir / "a"), b(dir / "b");
    for (bool good : {false, true}) {
        Link x, y;
        x.start("", "正确密码123", a, 43995);
        auto future = std::async(std::launch::async, [&] {
            try {
                for (int i = 0; i < 2000; i++) {
                    if (x.acceptPeer(a))
                        return true;
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
            } catch (std::exception &e) {
                std::cerr << e.what() << "\n";
            }
            return false;
        });
        try {
            y.start("127.0.0.1", good ? "正确密码123" : "错误密码123", b, 43995);
        } catch (std::exception &e) {
            std::cerr << e.what() << "\n";
        }
        check(future.get() == good && (!y.peer.empty()) == good, "配对结果异常");
        if (good)
            check(x.peer == b.id() && y.peer == a.id());
    }
    fs::remove_all(dir);
    std::cout << "PASS pairing\n";
}
