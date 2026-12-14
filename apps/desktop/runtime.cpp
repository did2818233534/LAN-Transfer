#include "runtime.hpp"
#include "application/engine.hpp"
Runtime::Runtime(S root)
    : worker([this, root] {
          try {
              Engine engine(fs::u8path(root));
              bool active = false;
              while (!done) {
                  S input;
                  {
                      std::lock_guard guard(lock);
                      if (!jobs.empty()) {
                          input = std::move(jobs.front());
                          jobs.pop_front();
                      }
                  }
                  auto r = engine.call(input.empty() ? J() : J::parse(input));
                  if (!r.is_null()) {
                      active = r.value("active", false);
                      std::lock_guard guard(lock);
                      result = r.dump(-1, ' ', false, J::error_handler_t::replace);
                  }
                  std::this_thread::sleep_for(std::chrono::milliseconds(active ? 2 : 25));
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
void Runtime::submit(S cmd) {
    std::lock_guard guard(lock);
    jobs.push_back(std::move(cmd));
}
S Runtime::take() {
    std::lock_guard guard(lock);
    return std::exchange(result, S{});
}
