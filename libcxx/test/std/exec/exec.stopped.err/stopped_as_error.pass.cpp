//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.stopped.err] stopped_as_error

#include <cassert>
#include <concepts>
#include <exception>
#include <execution>
#include <memory>
#include <stop_token>
#include <type_traits>
#include <utility>

#include "test_macros.h"

namespace ex = std::execution;
using ex::set_error_t;
using ex::set_stopped_t;
using ex::set_value_t;

template <class S>
concept CanTransform =
    requires(S&& s) { ex::stopped_as_error.transform_sender(ex::set_value, std::forward<S>(s), ex::env<>{}); };

using Stop     = decltype(ex::just_stopped());
using Adaptor  = ex::stopped_as_error_t;
using Error    = std::unique_ptr<int>;
using Closure  = decltype(ex::stopped_as_error(Error{}));
using MoveOnly = decltype(ex::just(Error{}));
static_assert(!std::invocable<Adaptor>);
static_assert(!std::invocable<Adaptor, int, int>);
static_assert(!std::invocable<Adaptor, Stop, int (&)[2]>);
static_assert(!std::invocable<Adaptor, Stop, Error&>);
static_assert(!std::invocable<Adaptor, Error&>);
static_assert(!std::invocable<Adaptor, MoveOnly&, int>);
static_assert(!std::invocable<Closure&, Stop>);
static_assert(!std::invocable<const Closure, Stop>);
static_assert(std::invocable<Closure, Stop>);
static_assert(!CanTransform<Stop>);
static_assert(!CanTransform<decltype(ex::just_stopped() | ex::stopped_as_error(Error{}))&>);

struct Scheduler {
  using scheduler_concept = ex::scheduler_tag;
  int id;
  constexpr auto schedule() const noexcept { return ex::just(); }
  constexpr auto query(ex::get_forward_progress_guarantee_t) const noexcept {
    return ex::forward_progress_guarantee::weakly_parallel;
  }
  constexpr bool operator==(const Scheduler&) const = default;
};

struct ValueDomain {};
struct StopDomain {};
struct ErrorDomain {};
struct Query : std::forwarding_query_t {};

struct QualifiedSender {
  using sender_concept = ex::sender_tag;

  template <class Self>
    requires(!std::is_lvalue_reference_v<Self>)
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(int)>{};
  }

  template <class Self, class Env>
    requires std::is_lvalue_reference_v<Self>
  static consteval auto get_completion_signatures() {
    if constexpr (requires(const Env& env) { env.query(Query{}); })
      return ex::completion_signatures<set_value_t(long)>{};
    else
      return ex::completion_signatures<set_value_t(int)>{};
  }
};

struct Attributes {
  constexpr int query(Query) const noexcept { return 42; }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_value_t>) const noexcept { return {1}; }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_stopped_t>) const noexcept { return {2}; }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_error_t>) const noexcept { return {3}; }
  constexpr ValueDomain query(ex::get_completion_domain_t<set_value_t>) const noexcept { return {}; }
  constexpr StopDomain query(ex::get_completion_domain_t<set_stopped_t>) const noexcept { return {}; }
  constexpr ErrorDomain query(ex::get_completion_domain_t<set_error_t>) const noexcept { return {}; }
};

struct Sender {
  using sender_concept = ex::sender_tag;
  int& n;
  constexpr Attributes get_env() const noexcept { return {}; }

  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(int&, int), set_stopped_t(), set_error_t(int&)>{};
  }

  template <class R>
  struct Operation {
    using operation_state_concept = ex::operation_state_tag;
    R rcvr;
    int& n;
    constexpr void start() & noexcept {
      if (n > 0)
        ex::set_value(std::move(rcvr), n, 1);
      else if (n == 0)
        ex::set_stopped(std::move(rcvr));
      else
        ex::set_error(std::move(rcvr), n);
    }
  };

  template <class R>
  constexpr auto connect(R rcvr) && noexcept {
    return Operation<R>{std::move(rcvr), n};
  }
};

struct Domain {
  template <ex::sender S>
    requires std::same_as<ex::tag_of_t<S>, Adaptor>
  static constexpr auto transform_sender(set_value_t, S&&, const auto&) {
    return ex::just_error(99L);
  }
};

struct Customized : Sender {
  constexpr auto get_env() const noexcept { return ex::prop{ex::get_completion_domain<>, Domain{}}; }
};

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  constexpr void set_value(int& n, int x) && noexcept { result += (n += x); }
  constexpr void set_error(int& n) && noexcept { result += --n; }
  constexpr void set_error(long&& error) && noexcept { result += error++; }
};

constexpr bool test() {
  int n      = 0;
  long error = 17;
  Sender child{n};
  const auto sender = ex::stopped_as_error(child, error);
  error             = 0;
  using S           = decltype((sender));
  static_assert(std::same_as<ex::tag_of_t<S>, Adaptor>);
  static_assert(CanTransform<S>);
  static_assert(std::same_as<ex::tag_of_t<decltype(ex::transform_sender(sender, ex::env<>{}))>, ex::let_stopped_t>);
  using Expected = ex::completion_signatures<set_value_t(int&, int), set_error_t(long), set_error_t(int&)>;
  static_assert(std::same_as<ex::completion_signatures_of_t<S>, Expected>);
  static_assert(std::same_as<ex::completion_signatures_of_t<S, ex::env<>>, Expected>);
  static_assert(!ex::sends_stopped<S>);

  auto attrs = ex::get_env(sender);
  assert(attrs.query(Query{}) == 42);
  assert(ex::get_completion_scheduler<set_value_t>(attrs, ex::env<>{}) == Scheduler{1});
  static_assert(!std::invocable<ex::get_completion_scheduler_t<set_error_t>, decltype(attrs), ex::env<>>);
  static_assert(!std::invocable<ex::get_completion_scheduler_t<set_stopped_t>, decltype(attrs), ex::env<>>);
  static_assert(!std::invocable<ex::get_completion_domain_t<set_stopped_t>, decltype(attrs), ex::env<>>);
  static_assert(std::same_as<decltype(ex::get_completion_domain<set_value_t>(attrs, ex::env<>{})), ValueDomain>);
  static_assert(std::same_as<decltype(ex::get_completion_domain<set_error_t>(attrs, ex::env<>{})),
                             ex::indeterminate_domain<StopDomain, ErrorDomain>>);

  for (int path : {41, 0, -41, 0}) {
    int result = 0;
    auto op    = ex::connect(sender, Receiver{result});
    assert(result == 0);
    n = path;
    ex::start(op);
    assert(result == (path == 41 ? 42 : path == 0 ? 17 : -42));
    assert(n == (path == 0 ? 0 : result));
  }
  int result = 0;
  auto op    = ex::connect(Customized{{n}} | ex::stopped_as_error(17L), Receiver{result});
  ex::start(op);
  assert(result == 99);
  return true;
}

struct MoveReceiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  void set_value(Error value) && noexcept { result += *value; }
  void set_error(Error error) && noexcept { result -= *error; }
};

#ifndef TEST_HAS_NO_EXCEPTIONS
struct ThrowOnMove {
  bool& armed;
  explicit ThrowOnMove(bool& b) : armed(b) {}
  ThrowOnMove(ThrowOnMove&& other) : armed(other.armed) {
    if (armed)
      throw 42;
  }
};

struct ErrorReceiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  void set_error(ThrowOnMove&&) && noexcept { assert(false); }
  void set_error(std::exception_ptr error) && noexcept {
    try {
      std::rethrow_exception(error);
    } catch (int n) {
      result += n;
    }
  }
};
#endif

int main(int, char**) {
  static_assert(test());
  test();

  int result   = 0;
  auto closure = ex::stopped_as_error(std::make_unique<int>(42)) | ex::upon_error([](Error e) noexcept { return e; });
  auto op      = ex::connect(ex::just_stopped() | std::move(closure), MoveReceiver{result});
  ex::start(op);
  assert(result == 42);

  auto sender = ex::just(std::make_unique<int>(2)) | ex::stopped_as_error(std::make_unique<int>(17));
  static_assert(
      std::same_as<ex::completion_signatures_of_t<decltype(sender)>, ex::completion_signatures<set_value_t(Error)>>);
  auto success = ex::connect(std::move(sender), MoveReceiver{result});
  ex::start(success);
  assert(result == 44);
  auto stopped = ex::connect(ex::stopped_as_error(ex::just_stopped(), std::make_unique<int>(44)), MoveReceiver{result});
  ex::start(stopped);
  assert(result == 0);

#ifndef TEST_HAS_NO_EXCEPTIONS
  bool armed    = false;
  auto throwing = ex::just_stopped() | ex::stopped_as_error(ThrowOnMove(armed));
  static_assert(std::same_as<ex::completion_signatures_of_t<decltype(throwing)>,
                             ex::completion_signatures<set_error_t(ThrowOnMove), set_error_t(std::exception_ptr)>>);
  auto failure = ex::connect(std::move(throwing), ErrorReceiver{result});
  armed        = true;
  ex::start(failure);
  assert(result == 42);
#endif

#ifndef TEST_HAS_NO_THREADS
  ex::run_loop loop;
  auto sch = loop.get_scheduler();
  std::inplace_stop_source source;
  auto env       = ex::prop{std::get_stop_token, source.get_token()};
  auto scheduled = ex::schedule(sch) | ex::stopped_as_error(42);
  using S        = decltype(scheduled);
  static_assert(ex::dependent_sender<S>);
  static_assert(std::same_as<ex::completion_signatures_of_t<S, decltype(env)>,
                             ex::completion_signatures<set_value_t(), set_error_t(int)>>);
  static_assert(std::same_as<ex::completion_signatures_of_t<decltype(scheduled | ex::unstoppable)>,
                             ex::completion_signatures<set_value_t()>>);
  assert(ex::get_completion_scheduler<set_error_t>(ex::get_env(scheduled), env) == sch);
  static_assert(!std::invocable<ex::get_completion_scheduler_t<set_error_t>, ex::env_of_t<S>, ex::env<>>);

  // Both the original error and the cancellation error come from this loop.
  auto resumed = ex::continues_on(ex::just_error(1), sch) | ex::stopped_as_error(2L);
  assert(ex::get_completion_scheduler<set_error_t>(ex::get_env(resumed), env) == sch);
  static_assert(ex::dependent_sender<decltype(resumed)>);
  auto duplicate = ex::continues_on(ex::just_error(1), sch) | ex::stopped_as_error(2);
  static_assert(
      std::same_as<ex::completion_signatures_of_t<decltype(duplicate)>, ex::completion_signatures<set_error_t(int)>>);
  auto mapped = ex::schedule(sch) | ex::then([] {}) | ex::stopped_as_error(std::exception_ptr{});
  assert(ex::get_completion_scheduler<set_error_t>(ex::get_env(mapped), env) == sch);
  // Cancellation now adds no new signatures.
  static_assert(std::same_as<ex::completion_signatures_of_t<decltype(mapped)>,
                             ex::completion_signatures<set_value_t(), set_error_t(std::exception_ptr)>>);
  // Replacing the loop's stop token cannot resolve the other query needed
  // by an lvalue input, even when the rvalue input has fixed signatures.
  auto qualified = ex::continues_on(QualifiedSender{}, sch);
  using Written  = decltype(qualified | ex::unstoppable);
  using Joined   = decltype(ex::when_all(qualified));
  static_assert(ex::dependent_sender<Written&>);
  static_assert(ex::dependent_sender<const Written&>);
  static_assert(ex::dependent_sender<Joined&>);
  static_assert(
      std::same_as<ex::completion_signatures_of_t<Written&, ex::env<>>, ex::completion_signatures<set_value_t(int)>>);
  static_assert(
      std::same_as<ex::completion_signatures_of_t<Written&, Attributes>, ex::completion_signatures<set_value_t(long)>>);
  auto moved = ex::continues_on(ex::just(std::make_unique<int>()), sch) | ex::unstoppable;
  static_assert(
      std::same_as<ex::completion_signatures_of_t<decltype(moved)>, ex::completion_signatures<set_value_t(Error)>>);

  auto read = ex::read_env(std::get_stop_token);
  static_assert(ex::dependent_sender<decltype(read | ex::stopped_as_error(1))>);
  static_assert(ex::dependent_sender<decltype(ex::continues_on(read, sch) | ex::stopped_as_error(1))>);
#endif
  return 0;
}
