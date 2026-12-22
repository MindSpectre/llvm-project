//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads
// REQUIRES: std-at-least-c++26

// [exec.starts.on] The child starts on the requested loop, unless scheduling was cancelled.

#include <cassert>
#include <execution>
#include <memory>
#include <stop_token>
#include <thread>
#include <type_traits>
#include <utility>

#include "make_test_thread.h"

namespace ex = std::execution;

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  std::inplace_stop_token token;
  int& result;

  auto get_env() const noexcept { return ex::prop{std::get_stop_token, token}; }
  void set_value(int n) && noexcept { result = n; }
  void set_error(int n) && noexcept { result = -n; }
  void set_stopped() && noexcept { result = -1; }
};

void test(bool cancel) {
  ex::run_loop loop;
  auto sch = loop.get_scheduler();
  std::inplace_stop_source source;
  std::thread::id started;
  auto child   = ex::read_env(ex::get_start_scheduler) | ex::then([&, p = std::make_unique<int>(42)](auto s) noexcept {
                 assert(s == sch);
                 started = std::this_thread::get_id();
                 return *p;
                 });
  auto sender  = ex::starts_on(sch, std::move(child));
  using Sender = decltype(sender);
  static_assert(ex::dependent_sender<Sender>);
  static_assert(!ex::sends_stopped<Sender>);
  static_assert(ex::sends_stopped<Sender, ex::env_of_t<Receiver>>);
  static_assert(std::is_same_v<ex::completion_signatures_of_t<Sender, ex::env<>>,
                               ex::completion_signatures<ex::set_value_t(int)>>);
  int result = 0;
  Receiver receiver{source.get_token(), result};
  auto attrs = ex::get_env(sender);
  assert(ex::get_completion_scheduler<ex::set_value_t>(attrs, receiver.get_env()) == sch);
  assert(ex::get_completion_scheduler<ex::set_stopped_t>(attrs, receiver.get_env()) == sch);
  // Both cancellation and an inline stopped completion run on this loop.
  auto stopped = ex::starts_on(sch, ex::just_stopped());
  assert(ex::get_completion_scheduler<ex::set_stopped_t>(ex::get_env(stopped), receiver.get_env()) == sch);
  auto op = ex::connect(std::move(sender), receiver);
  assert(started == std::thread::id());
  ex::start(op);
  assert(started == std::thread::id());
  assert(result == 0);
  if (cancel)
    source.request_stop();
  loop.finish();
  auto worker = support::make_test_thread([&] { loop.run(); });
  auto id     = worker.get_id();
  worker.join();
  assert(started == (cancel ? std::thread::id() : id));
  assert(result == (cancel ? -1 : 42));
}

int main(int, char**) {
  test(false);
  test(true);

  ex::run_loop loop, other;
  auto sender = ex::starts_on(loop.get_scheduler(), ex::schedule(other.get_scheduler()));
  assert(ex::get_completion_scheduler<ex::set_value_t>(ex::get_env(sender), ex::env<>{}) == other.get_scheduler());

  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<ex::set_stopped_t>,
                                     ex::env_of_t<decltype(sender)>,
                                     ex::env_of_t<Receiver>>);

  int result = 0;
  auto op    = ex::connect(ex::starts_on(loop.get_scheduler(), ex::just_error(7)), Receiver{{}, result});
  ex::start(op);
  assert(result == 0);
  loop.finish();
  loop.run();
  assert(result == -7);
  return 0;
}
