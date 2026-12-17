#pragma once
#include <atomic>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
class Runtime {
    std::mutex lock;
    struct Job { std::string command, temporaryImage; };
    std::deque<Job> jobs;
    std::string result;
    std::atomic_bool done = false;
    std::thread worker;

  public:
    explicit Runtime(std::string home);
    ~Runtime();
    void submit(std::string cmd, std::string temporaryImage = {});
    std::string take();
};
