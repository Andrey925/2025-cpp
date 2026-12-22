#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <thread>

namespace testing {

class timeout_guard {
  public:
    explicit timeout_guard(std::chrono::seconds timeout = std::chrono::seconds(10))
        : worker_([this, timeout] {
              std::unique_lock lock(mutex_);

              const bool finished =
                  condition_.wait_for(lock, timeout, [this] { return finished_; });

              if (!finished) {
                  std::cerr << "[FAIL] Test timeout exceeded\n" << std::flush;

                  std::_Exit(EXIT_FAILURE);
              }
          }) {}

    timeout_guard(const timeout_guard&) = delete;

    timeout_guard& operator=(const timeout_guard&) = delete;

    ~timeout_guard() {
        {
            std::lock_guard lock(mutex_);
            finished_ = true;
        }

        condition_.notify_one();
    }

  private:
    std::mutex mutex_;
    std::condition_variable condition_;

    bool finished_ = false;

    std::jthread worker_;
};

} // namespace testing