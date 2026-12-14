#include "application/engine.hpp"
#include <future>
#include <iostream>
#include <thread>
struct Node {
    Engine e;
    J ui;
    Node(fs::path root) : e(root, {}, 43996) { step(); }
    void step(J cmd = nullptr) {
        auto v = e.call(cmd);
        if (!v.is_null())
            ui = v;
    }
    J rows() { return ui.at("rows"); }
    void post(S t) { step({{"op", "post"}, {"text", t}}); }
    void stop() { step({{"op", "stop"}}); }
};
void spin(Node &a, Node &b, int n = 200) {
    while (n--) {
        a.step();
        b.step();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}
void connectNodes(Node &a, Node &b) {
    J cmd = {{"op", "pair"}, {"password", "test pass1234"}};
    a.step(cmd);
    cmd["ip"] = "127.0.0.1";
    auto f = std::async(std::launch::async, [&] { b.step(cmd); });
    for (int i = 0; i < 100 && str(a.ui, "peer").empty(); i++) {
        a.step();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    f.get();
    check(!str(a.ui, "peer").empty() && str(a.ui, "peer") == str(b.ui, "me"),
          str(a.ui, "status") + str(b.ui, "status"));
    spin(a, b);
}
int main() {
    auto root = fs::temp_directory_path() / uid();
    fs::create_directories(root);
    {
        Node a(root / "a"), b(root / "b"), c(root / "c");
        a.post("你好🙂");
        auto src = root / "src";
        S payload(1200000, 'z');
        std::ofstream(src, std::ios::binary) << payload;
        a.step({{"op", "post"}, {"name", "测试.docx"}, {"size", payload.size()}, {"source", utf(src)}});
        fs::remove(src);
        check(a.rows().size() == 2, "offline");
        connectNodes(a, b);
        check(b.rows().size() == 2 && fs::is_empty(root / "b/download"), "metadata only");
        check(!a.rows()[1]["pending"].get<bool>(), "missing ACK");
        S id = str(b.rows()[1], "id");
        b.step({{"op", "get"}, {"id", id}});
        spin(a, b, 500);
        S result(payload.size(), 0);
        std::ifstream(root / "b/download" / id, std::ios::binary).read(result.data(), result.size());
        check(result == payload, "content");
        b.step({{"op", "forward"}, {"id", id}});
        spin(a, b);
        check(a.rows().size() == 3, "forward");
        a.stop();
        b.stop();
        a.post("only C");
        connectNodes(a, c);
        check(c.rows().size() == 1 && str(c.rows()[0], "text") == "only C", "cross-device leak");
        c.stop();
        a.stop();
        connectNodes(a, b);
        check(b.rows().size() == 3, "history replay");
        b.step({{"op", "delete"}, {"id", id}});
        check(!fs::exists(root / "b/download" / id));
        auto large = root / "large";
        std::ofstream(large) << "x";
        fs::resize_file(large, limit + 1);
        a.step({{"op", "post"}, {"name", "big.bin"}, {"size", limit + 1}, {"source", utf(large)}});
#ifndef _WIN32
        check(fs::is_symlink(fs::u8path(str(a.rows().back(), "source"))), "large link");
#endif
        fs::remove(large);
        spin(a, b);
        b.step({{"op", "get"}, {"id", str(b.rows().back(), "id")}});
        spin(a, b);
        auto missing = root / "b/download" / str(b.rows().back(), "id");
        check(!fs::exists(missing) && !fs::exists(missing.string() + ".part") &&
                  !b.rows().back().contains("source"),
              "stale source");
        check(fs::file_size(root / "b/download" / str(b.rows()[1], "id")) == payload.size(),
              "forward copy lost");
    }
    {
        Node a(root / "a");
        check(a.rows().size() == 5, "restart");
    }
    fs::remove_all(root);
    std::cout << "PASS chat\n";
}
