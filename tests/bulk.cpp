#include "application/engine.hpp"
#include <future>
#include <iostream>
#include <thread>
// Run in a writable directory with at least 3 GiB free. This test is opt-in.
int main() {
    auto dir = fs::current_path() / ("near-bulk-" + uid());
    fs::create_directories(dir);
    {
        Engine a(dir / "a", {}, 43997), b(dir / "b", {}, 43997);
        J A = a.call(), B = b.call();
        auto update = [](J &prev, J state) {
            if (!state.is_null())
                prev = std::move(state);
        };
        J cmd = {{"op", "pair"}, {"password", "test-only-bulk"}};
        a.call(cmd);
        cmd["ip"] = "127.0.0.1";
        auto f = std::async(std::launch::async, [&] { return b.call(cmd); });
        while (f.wait_for(std::chrono::milliseconds(1)) != std::future_status::ready)
            update(A, a.call());
        B = f.get();
        check(!str(B, "peer").empty(), "handshake");
        auto step = [&] {
            update(A, a.call());
            update(B, b.call());
        };
        for (int64_t size : std::array<int64_t, 5>{0, limit - 1, limit, limit + 1, 2147483648LL}) {
            auto file = dir / "payload";
            std::ofstream(file, std::ios::binary).close();
            fs::resize_file(file, size);
            if (size) {
                std::fstream x(file, std::ios::binary | std::ios::in | std::ios::out);
                x.seekp(size - 1);
                x.put('Z');
            }
            update(A,
                   a.call({{"op", "post"}, {"name", "payload.bin"}, {"size", size}, {"source", utf(file)}}));
            check(!A["rows"].empty(), str(A, "status"));
            auto id = str(A["rows"].back(), "id");
#ifndef _WIN32
            check(fs::is_symlink(dir / "a/download" / id) == (size > limit), "copy threshold");
#endif
            if (size <= limit)
                fs::remove(file);
            auto until = Clock::now() + std::chrono::minutes(4);
            while (B["rows"].empty() && Clock::now() < until)
                step();
            check(!B["rows"].empty() && fs::is_empty(dir / "b/download"), "unrequested download");
            auto start = Clock::now();
            update(B, b.call({{"op", "get"}, {"id", id}}));
            while (!B["rows"].back().contains("source") && Clock::now() < until) {
                step();
                check(!str(B, "peer").empty(), str(B, "status"));
            }
            auto dest = dir / "b/download" / id;
            check(fs::file_size(dest) == uint64_t(size), "length");
            if (size) {
                std::ifstream in(dest, std::ios::binary);
                in.seekg(size - 1);
                check(in.get() == 'Z', "tail");
            }
            std::cout << "PASS " << size << " bytes in "
                      << std::chrono::duration<double>(Clock::now() - start).count() << " s" << std::endl;
            J del = {{"op", "delete"}, {"id", id}};
            update(A, a.call(del));
            update(B, b.call(del));
            fs::remove(file);
        }
    }
    fs::remove_all(dir);
}
