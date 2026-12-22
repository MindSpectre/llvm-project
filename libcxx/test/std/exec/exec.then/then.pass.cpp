//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.then] then, upon_error, upon_stopped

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
  std::unique_ptr<int> value;

  constexpr std::unique_ptr<int> operator()(std::unique_ptr<int> x, int&& y) && noexcept {
    *value += *x + y;
    return std::move(value);
  }
};

using Input   = decltype(ex::just(std::make_unique<int>(1), 2));
using Closure = decltype(ex::then(MoveOnly{}));
static_assert(std::is_invocable_v<Closure, Input>);
static_assert(!std::is_invocable_v<Closure&, Input>);
static_assert(!std::is_invocable_v<const Closure, Input>);
static_assert(!std::is_invocable_v<Closure, Input&>);
static_assert(!std::is_invocable_v<ex::then_t, Input, MoveOnly&>);
static_assert(!std::is_invocable_v<ex::then_t, MoveOnly&>);
static_assert(!std::is_invocable_v<ex::then_t, int, MoveOnly>);
static_assert(!std::is_invocable_v<ex::upon_error_t, int, MoveOnly>);
static_assert(!std::is_invocable_v<ex::upon_stopped_t, int, MoveOnly>);
static_assert(!std::is_invocable_v<ex::then_t, Input, int (&)[2]>);

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& result;

  constexpr void set_value() && noexcept { ++result; }
  constexpr void set_value(int&& n) && noexcept { result += n; }
  constexpr void set_value(std::unique_ptr<int> p) && noexcept { result += *p; }
  constexpr void set_error(std::unique_ptr<int> p) && noexcept { result -= *p; }
  constexpr void set_stopped() && noexcept { result -= 1; }
};

constexpr bool test_continuations() {
  int result = 0;
  auto bound = ex::then(MoveOnly{std::make_unique<int>(10)});
  auto value = ex::just(std::make_unique<int>(3), 2) | std::move(bound);
  static_assert(std::is_same_v<ex::tag_of_t<decltype(value)>, ex::then_t>);
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(value)>,
                               ex::completion_signatures<set_value_t(std::unique_ptr<int>)>>);
  auto op = ex::connect(std::move(value), Receiver{result});
  assert(result == 0);
  ex::start(op);
  assert(result == 15);

  auto error = ex::upon_error(ex::just_error(3), [&](int&& n) noexcept { result += n; });
  static_assert(std::is_same_v<ex::tag_of_t<decltype(error)>, ex::upon_error_t>);
  static_assert(
      std::is_same_v<ex::completion_signatures_of_t<decltype(error)>, ex::completion_signatures<set_value_t()>>);
  auto op2 = ex::connect(error, Receiver{result});
  assert(result == 15);
  ex::start(op2);
  assert(result == 19);

  auto stopped = ex::upon_stopped(ex::just_stopped(), []() noexcept { return 5; });
  static_assert(std::is_same_v<ex::tag_of_t<decltype(stopped)>, ex::upon_stopped_t>);
  auto op3 = ex::connect(stopped, Receiver{result});
  ex::start(op3);
  assert(result == 24);

  const auto recover =
      ex::upon_stopped([]() noexcept { return 10; }) | ex::upon_error([](int e) noexcept { return 2 * e; });
  auto op4 = ex::connect(ex::just_stopped() | recover, Receiver{result});
  auto op5 = ex::connect(recover(ex::just_error(4)), Receiver{result});
  ex::start(op4);
  ex::start(op5);
  assert(result == 42);
  return true;
}

struct ExplicitCopy {
  int value;
  constexpr explicit ExplicitCopy(int n) : value(n) {}
  constexpr explicit ExplicitCopy(const ExplicitCopy&) = default;
  constexpr ExplicitCopy(ExplicitCopy&&)               = default;
  constexpr int operator()(int n) const noexcept { return value + n; }
};

struct ExplicitCopySender {
  using sender_concept = ex::sender_tag;

  constexpr ExplicitCopySender()                                   = default;
  constexpr explicit ExplicitCopySender(const ExplicitCopySender&) = default;
  constexpr ExplicitCopySender(ExplicitCopySender&&)               = default;

  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(int)>{};
  }

  constexpr auto connect(auto rcvr) const { return ex::connect(ex::just(1), std::move(rcvr)); }
};

constexpr bool test_explicit_copy() {
  ExplicitCopySender child;
  ExplicitCopy fn(41);
  auto sender = ex::then(child, fn);
  fn.value    = 0;
  int result  = 0;
  auto op     = ex::connect(std::move(sender), Receiver{result});
  ex::start(op);
  assert(result == 42);
  return true;
}

struct Data {
  int number;
};

struct Select {
  constexpr int operator()(Data&&) const noexcept { return -1; }
  constexpr int operator()(const Data&& data) const { return data.number; }
};

constexpr bool test_const_prvalue() {
  auto check = [](auto input) {
    using Sigs = ex::completion_signatures_of_t<decltype(input), ex::env<>>;
    static_assert(std::is_same_v<Sigs, ex::completion_signatures<set_value_t(const Data&&)>>);
    auto selected = input | ex::then(Select{});
    static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(selected), ex::env<>>,
                                 ex::completion_signatures<set_value_t(int), set_error_t(std::exception_ptr)>>);
    auto sender = selected | ex::upon_error([](const std::exception_ptr&) noexcept { return -2; });
    int result  = 0;
    auto op     = ex::connect(sender, Receiver{result});
    ex::start(op);
    assert(result == 42);
  };
  check(ex::then(ex::just(), []() noexcept -> const Data { return {42}; }));
  check(ex::read_env([](const auto&) noexcept -> const Data { return {42}; }));
  return true;
}

constexpr bool test_references() {
  Data data{3};
  auto input  = ex::then(ex::just(), [&]() noexcept -> Data& { return data; });
  auto member = ex::then(input, &Data::number);
  static_assert(std::is_same_v<ex::completion_signatures_of_t<const decltype(member)&>,
                               ex::completion_signatures<set_value_t(int&)>>);
  auto update = ex::then([](int& n) noexcept { n *= 7; });
  int calls   = 0;
  auto op     = ex::connect(member | update, Receiver{calls});
  assert(calls == 0 && data.number == 3);
  ex::start(op);
  assert(calls == 1 && data.number == 21);

  auto rvalue = ex::then(ex::just(Data{6}), &Data::number);
  static_assert(
      std::is_same_v<ex::completion_signatures_of_t<decltype(rvalue)>, ex::completion_signatures<set_value_t(int&&)>>);
  auto op2 = ex::connect(rvalue, Receiver{calls});
  ex::start(op2);
  assert(calls == 7);
  return true;
}

constexpr bool test_passthrough() {
  int result = 0;
  // Unselected channels need no invocable.
  auto error   = ex::just_error(std::make_unique<int>(8)) | ex::then(0) | ex::upon_stopped(0);
  auto stopped = ex::just_stopped() | ex::then(0) | ex::upon_error(0);
  auto value   = ex::just(10) | ex::upon_error(0) | ex::upon_stopped(0);
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(error)>,
                               ex::completion_signatures<set_error_t(std::unique_ptr<int>)>>);
  static_assert(ex::sends_stopped<decltype(stopped)>);
  auto op  = ex::connect(std::move(error), Receiver{result});
  auto op2 = ex::connect(stopped, Receiver{result});
  auto op3 = ex::connect(value, Receiver{result});
  ex::start(op);
  assert(result == -8);
  ex::start(op2);
  assert(result == -9);
  ex::start(op3);
  assert(result == 1);
  return true;
}

struct Read : std::forwarding_query_t {
  template <class Env>
  constexpr auto operator()(const Env& env) const noexcept -> decltype(env.query(*this)) {
    return env.query(*this);
  }
};

struct AbstractEnv {
  virtual int query(Read) const noexcept = 0;
};

using Dependent = decltype(ex::read_env(Read{}) | ex::then([](int) noexcept { return 1; }));
static_assert(ex::dependent_sender<Dependent>);
static_assert(ex::sender_in<Dependent, const AbstractEnv&>);
static_assert(!ex::sender_in<Dependent, ex::env<>>);
static_assert(!ex::sender_in<Dependent, ex::prop<Read, Data>>);
static_assert(std::is_same_v<ex::completion_signatures_of_t<Dependent, ex::prop<Read, int>>,
                             ex::completion_signatures<set_value_t(int)>>);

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

void test_exceptions() {
  auto check = [](auto sender) {
    static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(sender)>,
                                 ex::completion_signatures<set_value_t(), set_error_t(std::exception_ptr)>>);
    int result = 0;
    auto op    = ex::connect(sender, ErrorReceiver{result});
    assert(result == 0);
    ex::start(op);
    assert(result == 16);
  };
  auto fail = [](auto...) { throw 16; };
  check(ex::then(ex::just(), fail));
  check(ex::upon_error(ex::just_error(4), fail));
  check(ex::upon_stopped(ex::just_stopped(), fail));
}
#endif

int main(int, char**) {
  static_assert(test_continuations());
  test_continuations();
  static_assert(test_explicit_copy());
  test_explicit_copy();
  static_assert(test_const_prvalue());
  test_const_prvalue();
  static_assert(test_references());
  test_references();
  static_assert(test_passthrough());
  test_passthrough();
#ifndef TEST_HAS_NO_EXCEPTIONS
  test_exceptions();
#endif
  return 0;
}
