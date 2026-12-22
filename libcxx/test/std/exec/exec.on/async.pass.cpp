//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads
// REQUIRES: std-at-least-c++26

// [exec.on] Round trips between distinct execution resources.

#include <cassert>
#include <execution>
#include <memory>
#include <thread>
#include <utility>

#include "make_test_thread.h"

namespace ex = std::execution;

struct State {
  ex::run_loop caller;
  ex::run_loop worker;
  std::thread::id from;
  std::thread::id to;
  int result = 0;
};

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  State& state;
  auto get_env() const noexcept { return ex::prop{ex::get_start_scheduler, state.caller.get_scheduler()}; }
  void set_value(int n) && noexcept {
    state.result = n;
    state.to     = std::this_thread::get_id();
    state.worker.finish();
    state.caller.finish();
  }
};

void run(State& state, auto sender, bool back_to_caller) {
  auto op = ex::connect(std::move(sender), Receiver{state});
  ex::start(op);
  assert(state.from == std::thread::id());
  assert(state.result == 0);
  auto worker = support::make_test_thread([&] { state.worker.run(); });
  auto id     = worker.get_id();
  state.caller.run();
  worker.join();
  assert(state.result == 42);
  assert(state.from == (back_to_caller ? id : std::this_thread::get_id()));
  assert(state.to == (back_to_caller ? std::this_thread::get_id() : id));
}

int main(int, char**) {
  {
    State state;
    auto child = ex::just(std::make_unique<int>(42)) | ex::then([&](auto p) noexcept {
                   state.from = std::this_thread::get_id();
                   return *p;
                 });
    run(state, ex::on(state.worker.get_scheduler(), std::move(child)), true);
  }
  {
    State state;
    auto child   = ex::schedule(state.worker.get_scheduler());
    auto closure = ex::then([&, p = std::make_unique<int>(42)]() noexcept {
      state.from = std::this_thread::get_id();
      return *p;
    });
    auto sender  = child | ex::on(state.caller.get_scheduler(), std::move(closure));
    assert(ex::get_completion_scheduler<ex::set_value_t>(ex::get_env(sender), Receiver{state}.get_env()) ==
           state.worker.get_scheduler());
    run(state, std::move(sender), false);
  }
  {
    // An inline child of starts_on completes on the first loop. The closure
    // runs on the second loop and returns to the first, away from sync_wait.
    ex::run_loop first, second;
    auto a       = support::make_test_thread([&] { first.run(); });
    auto b       = support::make_test_thread([&] { second.run(); });
    auto child   = ex::just() | ex::then([id = a.get_id()]() noexcept { assert(std::this_thread::get_id() == id); });
    auto closure = ex::then([id = b.get_id()]() noexcept { assert(std::this_thread::get_id() == id); });
    auto trip    = child | ex::on(second.get_scheduler(), closure) |
                   ex::then([id = a.get_id()]() noexcept { assert(std::this_thread::get_id() == id); });
    auto result  = std::this_thread::sync_wait(ex::starts_on(first.get_scheduler(), std::move(trip)));
    assert(result);
    first.finish();
    second.finish();
    a.join();
    b.join();
  }
  return 0;
}
