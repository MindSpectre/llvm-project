//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads
// REQUIRES: std-at-least-c++26

// [exec.continues.on] Start on the caller and deliver every channel on the run_loop.

#include <cassert>
#include <exception>
#include <execution>
#include <memory>
#include <stop_token>
#include <thread>
#include <type_traits>
#include <utility>

#include "test_macros.h"

namespace ex = std::execution;

struct Throwing {
#ifndef TEST_HAS_NO_EXCEPTIONS
  Throwing() = default;
  Throwing(const Throwing&) { throw 42; }
#endif
};

struct Result {
  ex::run_loop loop;
  std::inplace_stop_source source;
  int count = 0;
  int value = 0;
  std::thread::id thread;
};

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  Result& result;

  auto get_env() const noexcept { return ex::prop{std::get_stop_token, result.source.get_token()}; }
  void finish(int value) noexcept {
    ++result.count;
    result.value  = value;
    result.thread = std::this_thread::get_id();
    result.loop.finish();
  }
  void set_value(std::unique_ptr<int> p, int n) && noexcept { finish(*p + n); }
  void set_error(std::unique_ptr<int> p) && noexcept { finish(-*p); }
  void set_stopped() && noexcept { finish(-1); }
#ifndef TEST_HAS_NO_EXCEPTIONS
  void set_value(Throwing&&) && noexcept { assert(false); }
  void set_error(std::exception_ptr p) && noexcept {
    try {
      std::rethrow_exception(p);
    } catch (int n) {
      finish(n);
    }
  }
#endif
};

template <class Tag, class Sender>
void test(Sender input, int expected, bool stop = false) {
  Result result;
  auto sch    = result.loop.get_scheduler();
  auto sender = std::move(input) | ex::continues_on(sch);
  auto attrs  = ex::get_env(sender);
  assert(ex::get_completion_scheduler<Tag>(attrs, ex::env<>{}) == sch);
  auto env = Receiver{result}.get_env();
  assert(ex::get_completion_scheduler<ex::set_stopped_t>(attrs, env) == sch);
  if constexpr (std::is_same_v<Tag, ex::set_stopped_t>)
    assert(ex::get_completion_scheduler<Tag>(attrs) == sch);
  static_assert(ex::sends_stopped<decltype(sender), ex::env_of_t<Receiver>>);
  auto op = ex::connect(std::move(sender), Receiver{result});
  assert(result.count == 0);
  ex::start(op);
  assert(result.count == 0);
  if (stop)
    result.source.request_stop();

  std::thread worker([&] { result.loop.run(); });
  auto id = worker.get_id();
  worker.join();
  assert(result.thread == id);
  assert(result.count == 1);
  assert(result.value == expected);
}

// A derived scheduler can send scheduling errors to a different loop.
using LoopScheduler = decltype(std::declval<ex::run_loop&>().get_scheduler());
struct DerivedScheduler : LoopScheduler {
  using LoopScheduler::query;
  LoopScheduler other;
  LoopScheduler query(ex::get_completion_scheduler_t<ex::set_error_t>) const noexcept { return other; }

  struct Task {
    using sender_concept = ex::sender_tag;
    DerivedScheduler get_env() const noexcept;
    template <class>
    static consteval auto get_completion_signatures() {
      return ex::completion_signatures<ex::set_value_t(), ex::set_error_t(long)>{};
    }
  };
  Task schedule() const noexcept;
};

using Mixed = decltype(ex::continues_on(ex::just_error(42), std::declval<DerivedScheduler>()));
static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<ex::set_error_t>, ex::env_of_t<Mixed>, ex::env<>>);

void test_source_attributes() {
  ex::run_loop loop;
  auto sch   = loop.get_scheduler();
  auto attrs = ex::get_env(ex::schedule_from(ex::schedule(sch)));
  assert(ex::get_completion_scheduler<ex::set_value_t>(attrs, ex::env<>{}) == sch);
  static_assert(
      std::is_same_v<decltype(ex::get_completion_domain<ex::set_value_t>(attrs, ex::env<>{})), ex::default_domain>);
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<ex::set_stopped_t>, decltype(attrs), ex::env<>>);
  static_assert(
      std::is_invocable_v<ex::get_completion_scheduler_t<ex::set_stopped_t>, decltype(attrs), ex::env_of_t<Receiver>>);
}

int main(int, char**) {
  test_source_attributes();
  auto caller  = std::this_thread::get_id();
  bool started = false;
  auto input   = ex::just() | ex::let_value([&]() noexcept {
                 assert(std::this_thread::get_id() == caller);
                 started = true;
                 return ex::just(std::make_unique<int>(40), 2);
                 });
  assert(!started);
  test<ex::set_value_t>(input, 42);
  assert(started);
  test<ex::set_error_t>(ex::just_error(std::make_unique<int>(7)), -7);
  test<ex::set_stopped_t>(ex::just_stopped(), -1);
  test<ex::set_value_t>(input, -1, true);
  test<ex::set_error_t>(ex::just_error(std::make_unique<int>(7)), -1, true);

#ifndef TEST_HAS_NO_EXCEPTIONS
  Throwing value;
  auto ref     = ex::just() | ex::then([&]() noexcept -> Throwing& { return value; });
  using Sender = decltype(ex::continues_on(ref, std::declval<ex::run_loop&>().get_scheduler()));
  static_assert(
      std::is_same_v<ex::completion_signatures_of_t<Sender, ex::env<>>,
                     ex::completion_signatures<ex::set_value_t(Throwing), ex::set_error_t(std::exception_ptr)>>);
  test<ex::set_error_t>(ref, 42);
#endif
  return 0;
}
