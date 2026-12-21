//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.bulk] bulk, bulk_chunked, bulk_unchunked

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
  std::unique_ptr<int> p;
  void operator()(auto...) const noexcept;
};

template <class Tag>
constexpr void check_constraints() {
  using Sender = decltype(ex::just());
  using Policy = decltype((ex::seq));
  using Fn     = decltype([](auto...) noexcept {});
  static_assert(!std::is_invocable_v<Tag, int, Policy, int, Fn>);
  static_assert(!std::is_invocable_v<Tag, Sender, int, int, Fn>);
  static_assert(!std::is_invocable_v<Tag, Sender, Policy, double, Fn>);
  static_assert(!std::is_invocable_v<Tag, Sender, Policy, int, MoveOnly>);
  static_assert(!std::is_invocable_v<Tag, int, int, Fn>);
  static_assert(!std::is_invocable_v<Tag, Policy, double, Fn>);
  static_assert(!std::is_invocable_v<Tag, Policy, int, MoveOnly>);
  static_assert(!ex::sender_in<decltype(Tag()(Sender{}, ex::seq, 1, [] {})), ex::env<>>);
}

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  constexpr void set_value() && noexcept { ++result; }
  constexpr void set_value(std::unique_ptr<int> p, int&& n) && noexcept { result += *p + n; }
  constexpr void set_error(std::unique_ptr<int> p) && noexcept { result -= *p; }
  constexpr void set_stopped() && noexcept { --result; }
};

struct Count {
  int (&counts)[5];
  constexpr void operator()(short&& i, std::unique_ptr<int>& p, int& n) & noexcept {
    assert(0 <= i && i < 5);
    ++counts[i];
    *p += i;
    ++n;
  }
  constexpr void operator()(short&& begin, short&& end, std::unique_ptr<int>& p, int& n) & noexcept {
    assert(0 <= begin && begin < end && end <= 5);
    for (short i = begin; i < end; ++i)
      (*this)(short(i), p, n);
  }
};

template <class Tag>
constexpr bool test(Tag algo) {
  check_constraints<Tag>();
  for (short n : {0, 5}) {
    int counts[5]    = {};
    int result       = 0;
    const auto bound = algo(ex::seq, n, Count{counts});
    auto sender      = ex::just(std::make_unique<int>(20), 7) | bound;
    static_assert(std::is_same_v<ex::tag_of_t<decltype(sender)>, Tag>);
    static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(sender)>,
                                 ex::completion_signatures<set_value_t(std::unique_ptr<int>, int)>>);
    auto op = ex::connect(std::move(sender), Receiver{result});
    assert(result == 0);
    for (int count : counts)
      assert(count == 0);
    ex::start(op);
    assert(result == (n == 0 ? 27 : 42));
    for (int count : counts)
      assert(count == (n == 0 ? 0 : 1));
  }

  // The callback need not be invocable when the child sends no values.
  auto error = algo(ex::just_error(std::make_unique<int>(8)), ex::par, 3, 0);
  auto stop  = algo(ex::just_stopped(), ex::par_unseq, 3, 0);
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(error)>,
                               ex::completion_signatures<set_error_t(std::unique_ptr<int>)>>);
  static_assert(
      std::is_same_v<ex::completion_signatures_of_t<decltype(stop)>, ex::completion_signatures<set_stopped_t()>>);
  int result = 0;
  auto op    = ex::connect(std::move(error), Receiver{result});
  auto op2   = ex::connect(stop, Receiver{result});
  ex::start(op);
  assert(result == -8);
  ex::start(op2);
  assert(result == -9);

  int calls = 0;
  auto one  = algo(ex::just(), ex::unseq, true, [&](bool first, auto...) noexcept {
    assert(!first);
    ++calls;
  });
  auto op3  = ex::connect(one, Receiver{result});
  ex::start(op3);
  assert(calls == 1 && result == -8);
  return true;
}

constexpr bool test_references() {
  int value = 0;
  const auto chain =
      ex::bulk(ex::seq, 3, [](int i, int& n) noexcept { n += i; }) |
      ex::bulk_chunked(ex::seq, 4, [](int b, int e, int& n) noexcept { n += e - b; }) |
      ex::bulk_unchunked(ex::seq, 5, [](int, int& n) noexcept { ++n; });
  auto sender = chain(ex::just() | ex::then([&]() noexcept -> int& { return value; }));
  static_assert(std::is_same_v<ex::completion_signatures_of_t<const decltype(sender)&>,
                               ex::completion_signatures<set_value_t(int&)>>);
  int result = 0;
  auto op    = ex::connect(sender | ex::then([&](int& n) noexcept { assert(&n == &value); }), Receiver{result});
  assert(value == 0 && result == 0);
  ex::start(op);
  assert(value == 12 && result == 1);
  return true;
}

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

void test_exceptions(auto algo) {
  int calls   = 0;
  auto sender = algo(ex::just(), ex::seq, 6, [&](auto...) {
    ++calls;
    throw 42;
  });
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(sender)>,
                               ex::completion_signatures<set_value_t(), set_error_t(std::exception_ptr)>>);
  int result = 0;
  auto op    = ex::connect(sender, ErrorReceiver{result});
  assert(result == 0 && calls == 0);
  ex::start(op);
  assert(result == 42 && calls == 1);
}
#endif

int main(int, char**) {
  static_assert(test(ex::bulk));
  static_assert(test(ex::bulk_chunked));
  static_assert(test(ex::bulk_unchunked));
  static_assert(test_references());
  test(ex::bulk);
  test(ex::bulk_chunked);
  test(ex::bulk_unchunked);
  test_references();
#ifndef TEST_HAS_NO_EXCEPTIONS
  test_exceptions(ex::bulk);
  test_exceptions(ex::bulk_chunked);
  test_exceptions(ex::bulk_unchunked);
#endif
  return 0;
}
