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

// [exec.run.loop], execution::run_loop

#include <cassert>
#include <concepts>
#include <execution>
#include <functional>
#include <semaphore>
#include <stop_token>
#include <thread>
#include <type_traits>
#include <utility>

#include "make_test_thread.h"

namespace ex = std::execution;

using Scheduler = decltype(std::declval<ex::run_loop&>().get_scheduler());
using Sender    = ex::schedule_result_t<Scheduler>;

static_assert(std::is_nothrow_default_constructible_v<ex::run_loop>);
static_assert(!std::is_move_constructible_v<ex::run_loop>);
static_assert(!std::is_copy_constructible_v<ex::run_loop>);
static_assert(ex::scheduler<Scheduler>);
static_assert(ex::sender<Sender>);

using ValueOnly = ex::completion_signatures<ex::set_value_t()>;
using Stoppable = ex::completion_signatures<ex::set_value_t(), ex::set_stopped_t()>;
template <class Token>
using Env = ex::prop<std::get_stop_token_t, Token>;

static_assert(std::same_as<ex::completion_signatures_of_t<Sender, ex::env<>>, ValueOnly>);
static_assert(std::same_as<ex::completion_signatures_of_t<const Sender&, Env<std::never_stop_token>>, ValueOnly>);
static_assert(std::same_as<ex::completion_signatures_of_t<Sender, Env<std::inplace_stop_token>>, Stoppable>);

struct ThrowingCopy {
  using receiver_concept = ex::receiver_tag;
  ThrowingCopy()         = default;
  explicit ThrowingCopy(const ThrowingCopy&) noexcept(false) {}
  ThrowingCopy(ThrowingCopy&&) noexcept = default;
  void set_value() && noexcept {}
};

void test_scheduler() {
  ex::run_loop loop;
  ex::run_loop other;
  static_assert(noexcept(loop.get_scheduler()));
  static_assert(noexcept(loop.run()));
  static_assert(noexcept(loop.finish()));
  const auto sch = loop.get_scheduler();
  assert(sch == loop.get_scheduler());
  assert(sch != other.get_scheduler());
  static_assert(noexcept(ex::get_forward_progress_guarantee(sch)));
  static_assert(noexcept(ex::schedule(sch)));
  static_assert(noexcept(ex::schedule(loop.get_scheduler())));

  const auto sndr = ex::schedule(sch);
  static_assert(std::same_as<decltype(ex::get_completion_scheduler<ex::set_value_t>(ex::get_env(sndr))), Scheduler>);
  static_assert(std::same_as<decltype(ex::get_completion_scheduler<ex::set_stopped_t>(ex::get_env(sndr))), Scheduler>);
  assert(ex::get_completion_scheduler<ex::set_value_t>(ex::get_env(sndr)) == sch);
  assert(ex::get_completion_scheduler<ex::set_stopped_t>(ex::get_env(sndr)) == sch);

  // [exec.sched] Scheduling preserves the completion scheduler and domain queries.
  assert(ex::get_completion_scheduler<ex::set_value_t>(sch) == sch);
  assert(ex::get_completion_scheduler<ex::set_stopped_t>(sch) == sch);
  using Attrs          = ex::env_of_t<Sender>;
  using ErrorScheduler = ex::get_completion_scheduler_t<ex::set_error_t>;
  static_assert(
      std::invocable<ErrorScheduler, Scheduler, ex::env<>> == std::invocable<ErrorScheduler, Attrs, ex::env<>>);
  using ValueDomain = ex::get_completion_domain_t<ex::set_value_t>;
  static_assert(std::same_as<std::invoke_result_t<ValueDomain, Scheduler, ex::env<>>,
                             std::invoke_result_t<ValueDomain, Attrs, ex::env<>>>);

  ThrowingCopy r;
  static_assert(!noexcept(ex::connect(sndr, r)));
  static_assert(noexcept(ex::connect(sndr, std::move(r))));
  using Op = ex::connect_result_t<Sender, ThrowingCopy>;
  static_assert(ex::operation_state<Op>);
  static_assert(std::same_as<decltype(ex::connect(sndr, r)), Op>);
  [[maybe_unused]] auto op = ex::connect(sndr, r);
}

template <class F>
struct Receiver {
  using receiver_concept = ex::receiver_tag;
  F callback;
  void set_value() && noexcept { callback(); }
};

void test_fifo() {
  ex::run_loop loop;
  auto sndr          = ex::schedule(loop.get_scheduler());
  int order          = 0;
  auto third         = ex::connect(sndr, Receiver{[&] { order = 10 * order + 3; }});
  auto second        = ex::connect(sndr, Receiver{[&] { order = 10 * order + 2; }});
  auto enqueue_third = [&] {
    order = 10 * order + 1;
    ex::start(third);
  };
  auto first = ex::connect(sndr, Receiver{enqueue_third});
  ex::start(first);
  ex::start(second);
  loop.finish();
  assert(order == 0);
  loop.run();
  assert(order == 123);
}

struct StoppableReceiver {
  using receiver_concept = ex::receiver_tag;
  std::inplace_stop_token token;
  int& result;
  auto get_env() const noexcept { return ex::prop{std::get_stop_token, token}; }
  void set_value() && noexcept {
    assert(result == 0);
    result = 1;
  }
  void set_stopped() && noexcept {
    assert(result == 0);
    result = -1;
  }
};

void test_stop(bool stop) {
  ex::run_loop loop;
  std::inplace_stop_source source;
  int result = 0;
  auto op    = ex::connect(ex::schedule(loop.get_scheduler()), StoppableReceiver{source.get_token(), result});
  ex::start(op);
  if (stop)
    source.request_stop();
  loop.finish();
  loop.run();
  assert(result == (stop ? -1 : 1));
}

void test_cross_thread() {
  ex::run_loop loop;
  auto sndr = ex::schedule(loop.get_scheduler());
  std::binary_semaphore ready(0);
  std::thread::id completed_on;
  auto first         = ex::connect(sndr, Receiver{[&] { ready.release(); }});
  auto record_thread = [&] {
    completed_on = std::this_thread::get_id();
    ready.release();
  };
  auto second = ex::connect(sndr, Receiver{record_thread});
  ex::start(first);
  auto runner = support::make_test_thread([&] { loop.run(); });
  auto id     = runner.get_id();
  ready.acquire();
  ex::start(second);
  ready.acquire();
  loop.finish();
  runner.join();
  assert(completed_on == id);
}

void test_destroy_in_completion() {
  ex::run_loop loop;
  std::function<void()> destroy;
  auto recv = Receiver{[&] { destroy(); }};
  using Op  = ex::connect_result_t<Sender, decltype(recv)>;
  auto* op  = new Op(ex::connect(ex::schedule(loop.get_scheduler()), std::move(recv)));
  destroy   = [&] {
    delete op;
    op = nullptr;
    loop.finish();
  };
  ex::start(*op);
  loop.run();
  assert(op == nullptr);
}

int main(int, char**) {
  {
    ex::run_loop loop;
    loop.finish();
    loop.run();
  }
  test_scheduler();
  test_fifo();
  test_stop(false);
  test_stop(true);
  test_cross_thread();
  test_destroy_in_completion();
  return 0;
}
