//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads
// REQUIRES: std-at-least-c++26

// [exec.when.all] Concurrent arrivals publish all values to the last receiver.

#include <atomic>
#include <cassert>
#include <execution>
#include <latch>
#include <memory>
#include <utility>

#include "make_test_thread.h"

namespace ex = std::execution;

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  ex::run_loop& left;
  ex::run_loop& right;
  std::atomic<int>& calls;

  void set_value(std::unique_ptr<int>&& x, int&& y) && noexcept {
    assert(*x == 1 && y == 2);
    ++calls;
    left.finish();
    right.finish();
  }
  void set_stopped() && noexcept { assert(false); }
};

int main(int, char**) {
  for (int i = 0; i != 10; ++i) {
    std::atomic<int> calls{0};
    std::latch gate(2);
    ex::run_loop left, right;
    auto first  = ex::schedule(left.get_scheduler()) | ex::then([&]() noexcept {
                   auto result = std::make_unique<int>(1);
                   gate.arrive_and_wait();
                   return result;
                  });
    auto second = ex::schedule(right.get_scheduler()) | ex::then([&]() noexcept {
                    gate.arrive_and_wait();
                    return 2;
                  });
    auto op     = ex::connect(ex::when_all(first, second), Receiver{left, right, calls});
    ex::start(op);
    assert(calls == 0);
    auto worker = support::make_test_thread([&] { left.run(); });
    right.run();
    worker.join();
    assert(calls == 1);
  }
  return 0;
}
