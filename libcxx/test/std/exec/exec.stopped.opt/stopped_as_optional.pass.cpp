//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.stopped.opt] stopped_as_optional

#include <cassert>
#include <concepts>
#include <exception>
#include <execution>
#include <memory>
#include <optional>
#include <stop_token>
#include <tuple>
#include <utility>

#include "test_macros.h"

namespace ex = std::execution;
using ex::set_error_t;
using ex::set_stopped_t;
using ex::set_value_t;

template <class S>
concept CanTransform =
    requires(S&& s) { ex::stopped_as_optional.transform_sender(ex::set_value, std::forward<S>(s), ex::env<>{}); };

using MoveOnly = decltype(ex::just(std::make_unique<int>()));
static_assert(!std::invocable<ex::stopped_as_optional_t>);
static_assert(!std::invocable<ex::stopped_as_optional_t, int>);
static_assert(!std::invocable<ex::stopped_as_optional_t, MoveOnly&>);
static_assert(!CanTransform<MoveOnly>);

struct Alternatives {
  using sender_concept = ex::sender_tag;
  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(int&), set_value_t(const int&)>{};
  }
};

// The value signature must be unique, even before decay, and nonempty.
template <class S>
using Adapted = decltype(ex::stopped_as_optional(std::declval<S>()));
template <class S>
concept Rejected = !ex::sender_in<Adapted<S>> && !ex::sender_in<Adapted<S>, ex::env<>>;
static_assert(Rejected<decltype(ex::just())>);
static_assert(Rejected<decltype(ex::just_stopped())>);
static_assert(Rejected<decltype(ex::just_error(1))>);
static_assert(Rejected<Alternatives>);

struct Read : std::forwarding_query_t {
  template <class Env>
  constexpr auto operator()(const Env& env) const noexcept -> decltype(env.query(*this)) {
    return env.query(*this);
  }
};

using Dependent = Adapted<decltype(ex::read_env(Read{}))>;
static_assert(ex::dependent_sender<Dependent>);
static_assert(!ex::sender_in<Dependent, ex::env<>>);
static_assert(std::same_as<ex::completion_signatures_of_t<Dependent, ex::prop<Read, int>>,
                           ex::completion_signatures<set_value_t(std::optional<int>)>>);

struct Scheduler {
  using scheduler_concept = ex::scheduler_tag;
  int id;
  constexpr auto schedule() const noexcept { return ex::just(); }
  constexpr auto query(ex::get_forward_progress_guarantee_t) const noexcept {
    return ex::forward_progress_guarantee::weakly_parallel;
  }
  constexpr bool operator==(const Scheduler&) const = default;
};

struct Value {};
struct Stopped {};
struct Error {};

struct Attributes {
  constexpr int query(Read) const noexcept { return 42; }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_value_t>) const noexcept { return {1}; }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_stopped_t>) const noexcept { return {2}; }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_error_t>) const noexcept { return {3}; }
  constexpr Value query(ex::get_completion_domain_t<set_value_t>) const noexcept { return {}; }
  constexpr Stopped query(ex::get_completion_domain_t<set_stopped_t>) const noexcept { return {}; }
  constexpr Error query(ex::get_completion_domain_t<set_error_t>) const noexcept { return {}; }
};

struct Sender {
  using sender_concept = ex::sender_tag;
  int& n;
  constexpr Attributes get_env() const noexcept { return {}; }

  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(int&), set_stopped_t(), set_error_t(int&)>{};
  }

  template <class Receiver>
  struct Operation {
    using operation_state_concept = ex::operation_state_tag;
    Receiver rcvr;
    int& n;
    constexpr void start() & noexcept {
      if (n > 0)
        ex::set_value(std::move(rcvr), n);
      else if (n == 0)
        ex::set_stopped(std::move(rcvr));
      else
        ex::set_error(std::move(rcvr), n);
    }
  };

  template <class Receiver>
  constexpr auto connect(Receiver rcvr) const noexcept {
    return Operation<Receiver>{std::move(rcvr), n};
  }
};

struct Domain {
  template <ex::sender S>
    requires std::same_as<ex::tag_of_t<S>, ex::stopped_as_optional_t>
  static constexpr auto transform_sender(set_value_t, S&&, const auto&) {
    return ex::just(std::optional<int>{41});
  }
};

struct Customized : Sender {
  constexpr auto get_env() const noexcept { return ex::prop{ex::get_completion_domain<>, Domain{}}; }
};

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  constexpr void set_value(std::optional<int>&& value) && noexcept { result += value ? ++*value : 1; }
  constexpr void set_error(int& error) && noexcept { result += --error; }
};

constexpr bool test() {
  int n             = 0;
  const auto sender = ex::stopped_as_optional(Sender{n});
  using S           = decltype((sender));
  static_assert(std::same_as<ex::tag_of_t<S>, ex::stopped_as_optional_t>);
  static_assert(CanTransform<S>);
  static_assert(std::same_as<ex::tag_of_t<decltype(ex::transform_sender(sender, ex::env<>{}))>, ex::let_stopped_t>);
  using Expected = ex::completion_signatures<set_value_t(std::optional<int>), set_error_t(int&)>;
  static_assert(std::same_as<ex::completion_signatures_of_t<S>, Expected>);
  static_assert(std::same_as<ex::completion_signatures_of_t<S, ex::env<>>, Expected>);
  static_assert(!ex::sends_stopped<S>);

  auto attrs = ex::get_env(sender);
  assert(attrs.query(Read{}) == 42);
  static_assert(!std::invocable<ex::get_completion_scheduler_t<set_value_t>, decltype(attrs), ex::env<>>);
  static_assert(!std::invocable<ex::get_completion_scheduler_t<set_stopped_t>, decltype(attrs), ex::env<>>);
  assert(ex::get_completion_scheduler<set_error_t>(attrs, ex::env<>{}) == Scheduler{3});
  static_assert(!std::invocable<ex::get_completion_domain_t<set_stopped_t>, decltype(attrs), ex::env<>>);
  static_assert(std::same_as<decltype(ex::get_completion_domain<set_value_t>(attrs, ex::env<>{})),
                             ex::indeterminate_domain<Value, Stopped>>);
  static_assert(std::same_as<decltype(ex::get_completion_domain<set_error_t>(attrs, ex::env<>{})), Error>);

  for (int path : {41, 0, -41}) {
    int result = 0;
    auto op    = ex::connect(sender, Receiver{result});
    assert(result == 0);
    n = path;
    ex::start(op);
    assert(result == (path == 41 ? 42 : path == 0 ? 1 : -42));
    assert(n == (path == -41 ? -42 : path));
  }
  int result = 0;
  auto op    = ex::connect(Customized{{n}} | ex::stopped_as_optional, Receiver{result});
  ex::start(op);
  assert(result == 42);
  return true;
}

using Pair = std::tuple<std::unique_ptr<int>, int>;
struct MoveReceiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  void set_value(std::optional<std::unique_ptr<int>>&& p) && noexcept { result += **p; }
  void set_value(std::optional<Pair>&& p) && noexcept { result += *std::get<0>(*p) + std::get<1>(*p); }
};

#ifndef TEST_HAS_NO_EXCEPTIONS
struct ThrowOnCopy {
  ThrowOnCopy() = default;
  ThrowOnCopy(const ThrowOnCopy&) { throw 42; }
  ThrowOnCopy(ThrowOnCopy&&) noexcept = default;
};

struct ErrorReceiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  void set_value(std::optional<ThrowOnCopy>) && noexcept { assert(false); }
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

#ifndef TEST_HAS_NO_THREADS
  // Both value and stopped completions of a schedule operation run on this loop.
  ex::run_loop loop;
  auto sch       = loop.get_scheduler();
  auto scheduled = ex::schedule(sch) | ex::then([]() noexcept { return 1; }) | ex::stopped_as_optional;
  std::inplace_stop_source source;
  auto env = ex::prop{std::get_stop_token, source.get_token()};
  assert(ex::get_completion_scheduler<set_value_t>(ex::get_env(scheduled), env) == sch);
  static_assert(
      !std::invocable<ex::get_completion_scheduler_t<set_stopped_t>, ex::env_of_t<decltype(scheduled)>, decltype(env)>);
  using Expected = ex::completion_signatures<set_value_t(std::optional<int>)>;
  static_assert(std::same_as<ex::completion_signatures_of_t<decltype(scheduled)>, Expected>);
  static_assert(std::same_as<ex::completion_signatures_of_t<decltype(scheduled | ex::unstoppable)>, Expected>);

  auto resumed = ex::continues_on(ex::just(1), sch) | ex::stopped_as_optional;
  assert(ex::get_completion_scheduler<set_value_t>(ex::get_env(resumed), env) == sch);

  // If cancellation can introduce an error, the signatures still depend on the environment.
  auto throwing = ex::schedule(sch) | ex::then([]() noexcept { return 1; }) | ex::upon_stopped([] { return 2; }) |
                  ex::stopped_as_optional;
  static_assert(ex::dependent_sender<decltype(throwing)>);
  static_assert(std::same_as<ex::completion_signatures_of_t<decltype(throwing), ex::env<>>, Expected>);
  static_assert(
      std::same_as<ex::completion_signatures_of_t<decltype(throwing), decltype(env)>,
                   ex::completion_signatures<set_value_t(std::optional<int>), set_error_t(std::exception_ptr)>>);

  // read_env can depend on the token type even when two token types give the same result.
  auto read    = ex::read_env(std::get_stop_token) | ex::then([](auto token) noexcept {
                if constexpr (std::same_as<decltype(token), std::stop_token>)
                  return 1L;
                else
                  return 1;
                 });
  auto adapted = read | ex::stopped_as_optional;
  static_assert(ex::dependent_sender<decltype(adapted)>);
  static_assert(ex::dependent_sender<decltype(ex::continues_on(read, sch) | ex::stopped_as_optional)>);
  using TokenEnv = ex::prop<std::get_stop_token_t, std::stop_token>;
  static_assert(std::same_as<ex::completion_signatures_of_t<decltype(adapted), TokenEnv>,
                             ex::completion_signatures<set_value_t(std::optional<long>)>>);
#endif

  int result  = 0;
  auto single = ex::connect(ex::just(std::make_unique<int>(1)) | ex::stopped_as_optional, MoveReceiver{result});
  ex::start(single);
  assert(result == 1);
  auto sender = ex::just(std::make_unique<int>(40), 1) | ex::stopped_as_optional;
  static_assert(std::same_as<ex::completion_signatures_of_t<decltype(sender)>,
                             ex::completion_signatures<set_value_t(std::optional<Pair>)>>);
  auto pair = ex::connect(std::move(sender), MoveReceiver{result});
  ex::start(pair);
  assert(result == 42);

#ifndef TEST_HAS_NO_EXCEPTIONS
  ThrowOnCopy value;
  auto closure = ex::then([&]() noexcept -> ThrowOnCopy& { return value; }) | ex::stopped_as_optional;
  auto op      = ex::connect(ex::just() | closure, ErrorReceiver{result});
  assert(result == 42);
  ex::start(op);
  assert(result == 84);
#endif
  return 0;
}
