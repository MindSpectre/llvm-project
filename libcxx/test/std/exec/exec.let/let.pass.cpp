//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.let] let_value, let_error, let_stopped

#include <cassert>
#include <exception>
#include <execution>
#include <memory>
#include <type_traits>
#include <utility>

#include "test_macros.h"

namespace ex = std::execution;
using ex::set_error_t;
using ex::set_stopped_t;
using ex::set_value_t;

struct MoveOnly {
  std::unique_ptr<int> sum;
  constexpr auto operator()(std::unique_ptr<int>& value, int& n) && noexcept {
    *sum += *value + n;
    return ex::just(std::move(sum));
  }
};

using Input   = decltype(ex::just(std::make_unique<int>(1), 2));
using Closure = decltype(ex::let_value(MoveOnly{}));
static_assert(std::is_invocable_v<Closure, Input>);
static_assert(!std::is_invocable_v<Closure&, Input>);
static_assert(!std::is_invocable_v<Closure, Input&>);
static_assert(!std::is_invocable_v<ex::let_value_t, Input, MoveOnly&>);
static_assert(!std::is_invocable_v<ex::let_value_t, MoveOnly&>);
static_assert(!std::is_invocable_v<ex::let_error_t, Input, int (&)[2]>);
static_assert(!std::is_invocable_v<ex::let_value_t, int, MoveOnly>);
static_assert(!std::is_invocable_v<ex::let_stopped_t, Input, MoveOnly>);

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& result;

  constexpr void set_value(int&& n) && noexcept { result += n; }
  constexpr void set_value(std::unique_ptr<int> p) && noexcept { result += *p; }
  constexpr void set_error(int&& n) && noexcept { result -= n; }
  constexpr void set_stopped() && noexcept { --result; }
};

constexpr bool test() {
  int result  = 0;
  auto next   = ex::let_value(MoveOnly{std::make_unique<int>(10)});
  auto sender = ex::just(std::make_unique<int>(3), 2) | std::move(next);
  static_assert(std::is_same_v<ex::tag_of_t<decltype(sender)>, ex::let_value_t>);
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(sender)>,
                               ex::completion_signatures<set_value_t(std::unique_ptr<int>)>>);
  auto op = ex::connect(std::move(sender), Receiver{result});
  assert(result == 0);
  ex::start(op);
  assert(result == 15);

  int calls    = 0;
  auto fail    = ex::let_value(ex::just(1), [&](int& n) noexcept {
    ++calls;
    return ex::just_error(2 * n);
  });
  auto recover = ex::let_error(fail, [&](int& n) noexcept {
    calls += n;
    return ex::just_stopped();
  });
  static_assert(std::is_same_v<ex::tag_of_t<decltype(recover)>, ex::let_error_t>);
  static_assert(
      std::is_same_v<ex::completion_signatures_of_t<decltype(recover)>, ex::completion_signatures<set_stopped_t()>>);
  auto resumed = ex::let_stopped(recover, [&]() noexcept {
    ++calls;
    return ex::just(27);
  });
  static_assert(std::is_same_v<ex::tag_of_t<decltype(resumed)>, ex::let_stopped_t>);
  auto op2 = ex::connect(resumed, Receiver{result});
  assert(calls == 0);
  ex::start(op2);
  assert(calls == 4 && result == 42);

  const auto pipe = ex::let_error([](int& n) noexcept { return ex::just(n); }) |
                    ex::let_stopped([]() noexcept { return ex::just(2); });
  auto op3        = ex::connect(ex::just_error(7) | pipe, Receiver{result});
  auto op4        = ex::connect(pipe(ex::just_stopped()), Receiver{result});
  ex::start(op3);
  ex::start(op4);
  assert(result == 51);

  auto op5 = ex::connect(ex::just_error(8) | ex::let_value(0), Receiver{result});
  auto op6 = ex::connect(ex::just_stopped() | ex::let_error(0), Receiver{result});
  ex::start(op5);
  ex::start(op6);
  assert(result == 42);
  return true;
}

struct Member {
  decltype(ex::just(0)) inner;
};

constexpr bool test_references() {
  Member original{ex::just(42)};
  auto input  = ex::then(ex::just(), [&]() noexcept -> const Member& { return original; });
  auto sender = ex::let_value(input, &Member::inner);
  int result  = 0;
  auto op     = ex::connect(sender, Receiver{result});
  ex::start(op);
  assert(result == 42);

  int value = 2;
  auto copy = ex::then(ex::just(), [&]() noexcept -> int& { return value; }) |
              ex::let_value([](int& n) noexcept { return ex::just(++n); });
  auto op2  = ex::connect(copy, Receiver{result});
  ex::start(op2);
  assert(value == 2 && result == 45);
  return true;
}

struct Read : std::forwarding_query_t {
  template <class Env>
  constexpr auto operator()(const Env& env) const noexcept -> decltype(env.query(*this)) {
    return env.query(*this);
  }
};

using Dependent = decltype(ex::read_env(Read{}) | ex::let_value([](int& n) noexcept { return ex::just(n); }));
static_assert(ex::dependent_sender<Dependent>);
static_assert(ex::sender_in<Dependent, ex::prop<Read, int>>);
static_assert(!ex::sender_in<Dependent, ex::env<>>);
static_assert(!ex::sender_in<Dependent, ex::prop<Read, Member>>);
static_assert(!ex::sender_in<Dependent, ex::prop<Read, std::unique_ptr<int>>>);
using Invalid = decltype(ex::read_env(Read{}) | ex::let_value([](int&) noexcept { return 42; }));
static_assert(!ex::sender_in<Invalid, ex::prop<Read, int>>);
using Inner = decltype(ex::just() | ex::let_value([]() noexcept { return ex::read_env(Read{}); }));
static_assert(ex::dependent_sender<Inner>);
static_assert(ex::sender_in<Inner, ex::prop<Read, int>>);
static_assert(!ex::sender_in<Inner, ex::env<>>);

#ifndef TEST_HAS_NO_EXCEPTIONS
struct ErrorReceiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  void set_value() && noexcept { assert(false); }
  void set_error(std::exception_ptr error) && noexcept {
    try {
      std::rethrow_exception(error);
    } catch (int n) {
      result += n;
    }
  }
};

struct ThrowOnCopy {
  ThrowOnCopy() = default;
  ThrowOnCopy(const ThrowOnCopy&) { throw 1; }
};

struct ThrowOnConnect {
  using sender_concept = ex::sender_tag;
  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t()>{};
  }

  template <class R>
  auto connect(R) const -> ex::connect_result_t<decltype(ex::just()), R> {
    throw 3;
  }
};

void test_exceptions() {
  auto check = [](auto sender, int expected) {
    static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(sender)>,
                                 ex::completion_signatures<set_value_t(), set_error_t(std::exception_ptr)>>);
    int result = 0;
    auto op    = ex::connect(sender, ErrorReceiver{result});
    assert(result == 0);
    ex::start(op);
    assert(result == expected);
  };
  ThrowOnCopy value;
  auto child = ex::then(ex::just(), [&]() noexcept -> const ThrowOnCopy& { return value; });
  check(ex::let_value(child, [](ThrowOnCopy&) noexcept { return ex::just(); }), 1);
  check(ex::let_error(ex::just_error(7), [](int&) -> decltype(ex::just()) { throw 2; }), 2);
  check(ex::let_stopped(ex::just_stopped(), []() noexcept { return ThrowOnConnect{}; }), 3);
}
#endif

int main(int, char**) {
  static_assert(test());
  test();
  static_assert(test_references());
  test_references();
#ifndef TEST_HAS_NO_EXCEPTIONS
  test_exceptions();
#endif
  return 0;
}
