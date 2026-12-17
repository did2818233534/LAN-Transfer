#include "application/engine.hpp"
#include <future>
#include <thread>
#include <iostream>

int main() {
    auto root = fs::temp_directory_path() / uid();
    fs::create_directories(root);
    const S payload(790000, 'z');
    std::ofstream(root / "sample", std::ios::binary) << payload;
    std::vector<uint32_t> ips{htonl(0x7f000011), htonl(0x7f000012), htonl(0x7f000013)};
    std::atomic<int> initial = 0, ready = 0, received = 0, images = 0, texts = 0;
    auto run = [&](int index) {
        auto home = root / std::to_string(index);
        // B and C can only discover A. They must learn about one another through A.
        Engine engine(home, {}, 43721, ips[index], {ips[0]});
        J ui = J::object();
        auto step = [&](J cmd = nullptr) {
            auto result = engine.call(cmd);
            if (!result.is_null()) ui = result;
        };
        auto until = [&](auto condition) {
            auto end = Clock::now() + std::chrono::seconds(15);
            while (!condition()) {
                check(Clock::now() < end, "timeout: " + str(ui, "status"));
                step();
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
        };
        if (index == 2)
            until([&] { return initial == 2; });
        step({{"op","deviceName"},{"value","测试机"+std::to_string(index)}});
        step({{"op","avatar"},{"value",std::to_string(index)}});
        step({{"op","pair"},{"password","group-test"}});
        if (index != 2) {
            until([&] { return ui.value("online",0) == 1; });
            ++initial;
        }
        until([&] { return ui.value("online",0) == 2; });
        ++ready;
        until([&] { return ready == 3; });
        step({{"op","post"},{"text",std::to_string(index)}});
        until([&] { return ui["rows"].size() >= 3; });
        auto match = [&](int offset) {
            for (auto &m:ui["rows"]) {
                if (m.value("mine",false)) continue;
                S expected=offset ? "" : "测试机"+str(m,"text");
                if (ui["names"].value(str(m,"peer"),"missing")!=expected) return false;
                if (ui["avatars"].value(str(m,"peer"),"") != std::to_string(std::stoi(str(m,"text"))+offset))
                    return false;
            }
            return true;
        };
        until([&]{return match(0);});
        ++texts;
        until([&] { return texts == 3; });
        step({{"op","deviceName"},{"value",""}});
        step({{"op","avatar"},{"value",std::to_string(index+3)}});
        until([&]{return match(3);});
        if (!index) {
            step({{"op","post"},{"source",utf(root/"sample")},{"name","sample.bin"},{"size",payload.size()}});
            until([&] { return !ui["rows"].back().value("pending",true) && received == 2; });
            ++received;
        } else {
            until([&] { return ui["rows"].size() == 4; });
            check(fs::is_empty(home/"download"), "unexpected auto-download");
            if (index == 1) {
                auto id = str(ui["rows"].back(),"id");
                step({{"op","get"},{"id",id}});
                until([&] { return ui["rows"].back().contains("source"); });
                S bytes(payload.size(),0);
                std::ifstream(home/"download"/id,std::ios::binary).read(bytes.data(),bytes.size());
                check(bytes == payload);
            } else {
                until([&] { return received >= 1; });
                check(fs::is_empty(home/"download"), "other recipient caused download");
            }
            ++received;
            until([&] { return received == 3; });
        }
        if (!index)
            step({{"op","post"},{"source",utf(root/"sample")},{"name","photo.PNG"},{"size",payload.size()}});
        until([&] { return ui["rows"].size()==5 && ui["rows"].back().contains("source"); });
        S original(payload.size(),0);
        std::ifstream(fs::u8path(str(ui["rows"].back(),"source")),std::ios::binary).read(original.data(),original.size());
        check(original == payload, "image original mismatch");
        ++images;
        until([&]{ return images == 3; });
    };
    auto a=std::async(std::launch::async,run,0), b=std::async(std::launch::async,run,1);
    run(2);
    a.get();
    b.get();
    fs::remove_all(root);
    std::cout << "PASS three-way discovery, fanout, independent opt-in download\n";
}
