#include "runtime.hpp"
#include "application/engine.hpp"
Runtime::Runtime(S root)
    : worker([this, root] {
          try {
              Engine engine(fs::u8path(root));
              int delay = 25;
              while (!done) {
                  Job job;
                  {
                      std::lock_guard guard(lock);
                      if (!jobs.empty()) {
                          job = std::move(jobs.front());
                          jobs.pop_front();
                      }
                  }
                  auto r = engine.call(job.command.empty() ? J() : J::parse(job.command));
                  if (!job.temporaryImage.empty()) {
                      std::error_code ec;
                      fs::remove(fs::u8path(job.temporaryImage), ec);
                  }
                  if (!r.is_null()) {
                      delay = r.value("online", 0) > 0 ? 2 : 25;
                      std::lock_guard guard(lock);
                      result = r.dump(-1, ' ', false, J::error_handler_t::replace);
                  }
                  std::this_thread::sleep_for(std::chrono::milliseconds(delay));
              }
          } catch (std::exception &e) {
              std::lock_guard guard(lock);
              result = J{{"status", e.what()}}.dump(-1, ' ', false, J::error_handler_t::replace);
          }
      }) {}
Runtime::~Runtime() {
    done = true;
    worker.join();
}
void Runtime::submit(S cmd, S temporaryImage) {
    std::lock_guard guard(lock);
    jobs.push_back({std::move(cmd), std::move(temporaryImage)});
}
S Runtime::take() {
    std::lock_guard guard(lock);
    return std::exchange(result, S{});
}
