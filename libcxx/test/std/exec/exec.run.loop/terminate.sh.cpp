//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads
// REQUIRES: std-at-least-c++26

// [exec.run.loop.ctor], ~run_loop()

// RUN: %{build}
// RUN: %{run} queued
// RUN: %{run} running

#include <cstdlib>
#include <exception>
#include <execution>
#include <string_view>

namespace ex = std::execution;

[[noreturn]] void destroy(ex::run_loop& loop) {
  std::set_terminate([] { std::_Exit(0); });
  loop.~run_loop();
  std::abort();
}

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  ex::run_loop& loop;
  void set_value() && noexcept { destroy(loop); }
};

int main(int, char** argv) {
  ex::run_loop loop;
  auto op = ex::connect(ex::schedule(loop.get_scheduler()), Receiver{loop});
  ex::start(op);
  if (std::string_view(argv[1]) == "queued")
    destroy(loop);
  // The queue is empty when the receiver destroys the running loop.
  loop.run();
  return 1;
}
