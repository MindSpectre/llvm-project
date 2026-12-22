//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads
// REQUIRES: std-at-least-c++26

// [exec.unstoppable] unstoppable

#include <cassert>
#include <concepts>
#include <execution>
#include <memory>
#include <stop_token>
#include <utility>

namespace ex = std::execution;

using Scheduler = decltype(std::declval<ex::run_loop&>().get_scheduler());

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  std::inplace_stop_token token;
  Scheduler scheduler;
  int& result;

  auto get_env() const noexcept {
    return ex::env{ex::prop{std::get_stop_token, token}, ex::prop{ex::get_start_scheduler, scheduler}};
  }

  void set_value() && noexcept { ++result; }
  void set_value(std::never_stop_token t) && noexcept {
    assert(!t.stop_possible());
    ++result;
  }
  void set_value(Scheduler s) && noexcept {
    assert(s == scheduler);
    ++result;
  }
  void set_value(std::unique_ptr<int> p) && noexcept { result = *p; }
};

struct StoppedReceiver {
  using receiver_concept = ex::receiver_tag;
  bool& stopped;
  void set_stopped() && noexcept { stopped = true; }
};

int main(int, char**) {
  std::inplace_stop_source source;
  source.request_stop();
  ex::run_loop loop;
  int result = 0;
  Receiver receiver{source.get_token(), loop.get_scheduler(), result};
  using Env = ex::env_of_t<Receiver>;

  // The schedule sender can now connect to a receiver without set_stopped.
  auto child  = ex::schedule(loop.get_scheduler());
  auto sender = ex::unstoppable(child);
  static_assert(ex::sends_stopped<decltype(child), Env>);
  static_assert(std::same_as<ex::completion_signatures_of_t<decltype(sender), Env>,
                             ex::completion_signatures<ex::set_value_t()>>);
  static_assert(std::same_as<decltype(sender),
                             decltype(ex::write_env(child, ex::prop{std::get_stop_token, std::never_stop_token{}}))>);
  auto op = ex::connect(sender, receiver);
  ex::start(op);
  loop.finish();
  loop.run();
  assert(result == 1);

  // Only the stop token is replaced. The start scheduler is still forwarded.
  auto token_op = ex::connect(ex::read_env(std::get_stop_token) | ex::unstoppable, receiver);
  ex::start(token_op);
  assert(result == 2);
  auto scheduler_op = ex::connect(ex::read_env(ex::get_start_scheduler) | ex::unstoppable, receiver);
  ex::start(scheduler_op);
  assert(result == 3);
  assert(std::get_stop_token(receiver.get_env()).stop_requested());

  auto move_only = ex::just(std::make_unique<int>(42));
  static_assert(!std::invocable<decltype(ex::unstoppable), decltype(move_only)&>);
  auto move_op = ex::connect(std::move(move_only) | ex::unstoppable, receiver);
  ex::start(move_op);
  assert(result == 42);

  // A sender can still complete with set_stopped independently of the token.
  bool stopped = false;
  auto stop    = ex::unstoppable(ex::just_stopped());
  static_assert(
      std::same_as<ex::completion_signatures_of_t<decltype(stop)>, ex::completion_signatures<ex::set_stopped_t()>>);
  auto stop_op = ex::connect(stop, StoppedReceiver{stopped});
  ex::start(stop_op);
  assert(stopped);
  return 0;
}
