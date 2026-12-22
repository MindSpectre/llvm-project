//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.set.value], [exec.set.error], [exec.set.stopped]

#include <cassert>
#include <concepts>
#include <execution>
#include <type_traits>

namespace ex = std::execution;

struct R {
  // Leave rejection of lvalues, const rvalues and wrong signal arities to the CPOs.
  void set_value() const volatile noexcept;
  void set_error(auto...) const volatile noexcept;
  void set_stopped(auto...) const volatile noexcept;
};

template <class CPO, class... Args>
constexpr bool check_receiver() {
  static_assert(std::semiregular<CPO>);
  static_assert(std::is_nothrow_invocable_v<const CPO&, R, Args...>);
  static_assert(std::same_as<std::invoke_result_t<CPO, R, Args...>, void>);
  static_assert(std::invocable<CPO, volatile R, Args...>);
  static_assert(!std::invocable<CPO, R&, Args...>);
  static_assert(!std::invocable<CPO, const R&, Args...>);
  static_assert(!std::invocable<CPO, const R, Args...>);
  static_assert(!std::invocable<CPO, int, Args...>);
  return true;
}

static_assert(check_receiver<ex::set_value_t>());
static_assert(check_receiver<ex::set_error_t, int>());
static_assert(check_receiver<ex::set_stopped_t>());
static_assert(!std::invocable<ex::set_value_t, R, int>);
static_assert(!std::invocable<ex::set_error_t, R>);
static_assert(!std::invocable<ex::set_error_t, R, int, int>);
static_assert(!std::invocable<ex::set_stopped_t, R, int>);

struct Payload {
  int value;
  constexpr explicit Payload(int i) : value(i) {}
  Payload(const Payload&) = delete;
};

struct Receiver {
  int& result;
  constexpr void set_value() && noexcept { result = 1; }
  constexpr void set_value(int& count, Payload&& p) && noexcept { result = ++count + p.value; }
  constexpr void set_error(Payload& p) && noexcept { result = --p.value; }
  constexpr void set_stopped() && noexcept { result = -1; }
};

constexpr bool test() {
  int result = 0;
  ex::set_value(Receiver{result});
  assert(result == 1);
  int count = 2;
  ex::set_value(Receiver{result}, count, Payload(4));
  assert(count == 3 && result == 7);
  Payload error(6);
  ex::set_error(Receiver{result}, error);
  assert(error.value == 5 && result == 5);
  ex::set_stopped(Receiver{result});
  assert(result == -1);
  return true;
}

int main(int, char**) {
  test();
  static_assert(test());
  return 0;
}
