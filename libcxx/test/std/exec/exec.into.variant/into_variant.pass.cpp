//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.into.variant] into_variant

#include <cassert>
#include <exception>
#include <execution>
#include <memory>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

#include "test_macros.h"

namespace ex = std::execution;
using ex::set_error_t;
using ex::set_stopped_t;
using ex::set_value_t;

using MoveOnly = decltype(ex::just(std::make_unique<int>(1)));
static_assert(std::is_invocable_v<ex::into_variant_t, MoveOnly>);
static_assert(!std::is_invocable_v<ex::into_variant_t, MoveOnly&>);
static_assert(!std::is_invocable_v<ex::into_variant_t, int>);
static_assert(!std::is_invocable_v<ex::into_variant_t>);

struct Alternatives {
  using sender_concept = ex::sender_tag;
  int path;
  int& n;

  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(),
                                     set_value_t(int&),
                                     set_value_t(const int&),
                                     set_value_t(std::unique_ptr<int>, int),
                                     set_error_t(int&),
                                     set_stopped_t()>{};
  }

  template <class Receiver>
  struct Operation {
    using operation_state_concept = ex::operation_state_tag;
    int path;
    int& n;
    Receiver rcvr;

    constexpr void start() & noexcept {
      switch (path) {
      case 0:
        return ex::set_value(std::move(rcvr));
      case 1:
        return ex::set_value(std::move(rcvr), n);
      case 2:
        return ex::set_value(std::move(rcvr), std::as_const(n));
      case 3:
        return ex::set_value(std::move(rcvr), std::make_unique<int>(40), 2);
      case 4:
        return ex::set_error(std::move(rcvr), n);
      default:
        return ex::set_stopped(std::move(rcvr));
      }
    }
  };

  template <class Receiver>
  constexpr auto connect(Receiver rcvr) const noexcept {
    return Operation<Receiver>{path, n, std::move(rcvr)};
  }
};

using Values = std::variant<std::tuple<>, std::tuple<int>, std::tuple<std::unique_ptr<int>, int>>;
struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& result;

  constexpr void set_value(Values&& value) && noexcept {
    if (value.index() == 0)
      result += 1;
    else if (value.index() == 1)
      result += ++std::get<0>(std::get<1>(value));
    else {
      auto& [a, b] = std::get<2>(value);
      result += *a + b;
    }
  }
  constexpr void set_error(int& error) && noexcept { result -= ++error; }
  constexpr void set_stopped() && noexcept { result -= 1; }
};

constexpr bool test_alternatives() {
  for (int path = 0; path != 6; ++path) {
    int n             = 7;
    int result        = 0;
    const auto sender = ex::into_variant(Alternatives{path, n});
    static_assert(std::is_same_v<ex::tag_of_t<decltype(sender)>, ex::into_variant_t>);
    static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype((sender))>,
                                 ex::completion_signatures<set_value_t(Values), set_error_t(int&), set_stopped_t()>>);
    auto op = ex::connect(sender, Receiver{result});
    assert(result == 0 && n == 7);
    ex::start(op);
    constexpr int expected[] = {1, 8, 8, 42, -8, -1};
    assert(result == expected[path]);
    assert(n == (path == 4 ? 8 : 7));
  }
  return true;
}

using Empty   = decltype(ex::just() | ex::into_variant);
using Error   = decltype(ex::just_error(42) | ex::into_variant);
using Stopped = decltype(ex::just_stopped() | ex::into_variant);
static_assert(std::is_same_v<ex::completion_signatures_of_t<Empty>,
                             ex::completion_signatures<set_value_t(std::variant<std::tuple<>>)>>);
static_assert(std::is_same_v<ex::completion_signatures_of_t<Error>, ex::completion_signatures<set_error_t(int)>>);
static_assert(std::is_same_v<ex::completion_signatures_of_t<Stopped>, ex::completion_signatures<set_stopped_t()>>);

struct Read : std::forwarding_query_t {
  template <class Env>
  constexpr auto operator()(const Env& env) const noexcept -> decltype(env.query(*this)) {
    return env.query(*this);
  }
};

using Dependent = decltype(ex::read_env(Read{}) | ex::into_variant);
static_assert(ex::dependent_sender<Dependent>);
static_assert(!ex::sender_in<Dependent, ex::env<>>);
static_assert(!ex::sender_in<Dependent, ex::prop<Read, std::unique_ptr<int>>>);
static_assert(std::is_same_v<ex::completion_signatures_of_t<Dependent, ex::prop<Read, int>>,
                             ex::completion_signatures<set_value_t(std::variant<std::tuple<int>>)>>);

struct Abstract {
  virtual void f() = 0;
};

// A valid alternative must not force instantiation of tuple<Abstract>
// before the other completion has been checked.
struct Invalid {
  using sender_concept = ex::sender_tag;

  template <class, class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(int), set_value_t(Abstract&)>{};
  }
};

static_assert(!ex::sender_in<decltype(Invalid{} | ex::into_variant), ex::env<>>);

// CHECK-TYPES also requires decay-copyable arguments on the error channel.
struct ErrorRef {
  using sender_concept = ex::sender_tag;

  template <class, class...>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_error_t(std::unique_ptr<int>&)>{};
  }
};

using InvalidError = decltype(ErrorRef{} | ex::into_variant);
static_assert(ex::sender_in<ErrorRef>);
static_assert(!ex::sender_in<InvalidError>);
static_assert(!ex::sender_in<InvalidError, ex::env<>>);

#ifndef TEST_HAS_NO_EXCEPTIONS
struct ThrowOnCopy {
  ThrowOnCopy() = default;
  ThrowOnCopy(const ThrowOnCopy&) { throw 1; }
  ThrowOnCopy(ThrowOnCopy&&) noexcept = default;
};

struct ThrowOnMove {
  ThrowOnMove()                            = default;
  ThrowOnMove(const ThrowOnMove&) noexcept = default;
  ThrowOnMove(ThrowOnMove&&) { throw 2; }
};

struct ErrorReceiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  void set_value(auto&&) && noexcept { assert(false); }
  void set_error(std::exception_ptr error) && noexcept {
    try {
      std::rethrow_exception(error);
    } catch (int n) {
      result += n;
    }
  }
};

template <class T>
void test_exceptions(int expected) {
  T value;
  auto adapt    = ex::then([&]() noexcept -> T& { return value; }) | ex::into_variant;
  auto sender   = ex::just() | adapt;
  using Variant = std::variant<std::tuple<T>>;
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(sender)>,
                               ex::completion_signatures<set_value_t(Variant), set_error_t(std::exception_ptr)>>);
  int result = 0;
  auto op    = ex::connect(sender, ErrorReceiver{result});
  assert(result == 0);
  ex::start(op);
  assert(result == expected);
}
#endif

int main(int, char**) {
  static_assert(test_alternatives());
  test_alternatives();
#ifndef TEST_HAS_NO_EXCEPTIONS
  test_exceptions<ThrowOnCopy>(1);
  test_exceptions<ThrowOnMove>(2);
#endif
  return 0;
}
