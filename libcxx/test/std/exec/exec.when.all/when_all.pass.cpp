//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads
// REQUIRES: std-at-least-c++26

// [exec.when.all] when_all

#include <cassert>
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

using MoveOnly = decltype(ex::just(std::make_unique<int>(1)));
static_assert(!std::is_invocable_v<ex::when_all_t>);
static_assert(!std::is_invocable_v<ex::when_all_t, MoveOnly, int>);
static_assert(!std::is_invocable_v<ex::when_all_t, MoveOnly&>);
static_assert(std::is_invocable_v<ex::when_all_t, MoveOnly>);
static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(ex::when_all(ex::just()))>,
                             ex::completion_signatures<set_value_t()>>);
static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(ex::when_all(ex::just(), ex::just_stopped()))>,
                             ex::completion_signatures<set_stopped_t()>>);

template <class... Sigs>
struct Sender {
  using sender_concept = ex::sender_tag;
  template <class, class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<Sigs...>{};
  }
};

using Multiple = Sender<set_value_t(int), set_value_t(int&)>;
using BadError = Sender<set_error_t(std::unique_ptr<int>&)>;
struct Abstract {
  virtual void f() = 0;
};
using BadValue = Sender<set_value_t(Abstract&)>;
static_assert(!ex::sender_in<decltype(ex::when_all(ex::just(), Multiple{})), ex::env<>>);
static_assert(!ex::sender_in<decltype(ex::when_all(BadError{})), ex::env<>>);
static_assert(!ex::sender_in<decltype(ex::when_all(BadValue{}, ex::just())), ex::env<>>);

struct Read : std::forwarding_query_t {
  template <class Env>
  constexpr auto operator()(const Env& env) const noexcept -> decltype(env.query(*this)) {
    return env.query(*this);
  }
};

struct Environment {
  Environment()              = default;
  Environment(Environment&&) = delete;
  int query(Read) const noexcept { return 42; }
};

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& calls;
  Environment get_env() const noexcept { return {}; }
  void set_value(int&& n, std::unique_ptr<int>&& p, int&& m, std::inplace_stop_token&& token) && noexcept {
    assert(n == 1 && *p == 2 && m == 42);
    assert(token.stop_possible() && !token.stop_requested());
    ++calls;
  }
};

void test_values() {
  auto token   = ex::read_env(std::get_stop_token);
  using Single = decltype(ex::when_all(token));
  static_assert(std::is_same_v<ex::completion_signatures_of_t<Single>,
                               ex::completion_signatures<set_value_t(std::inplace_stop_token)>>);
  auto sender = ex::when_all(ex::just(1, std::make_unique<int>(2)), ex::just(), ex::read_env(Read{}), token);
  using S     = decltype(sender);
  static_assert(std::is_same_v<ex::tag_of_t<S>, ex::when_all_t>);
  static_assert(ex::dependent_sender<S>);
  static_assert(!ex::sender_in<S, ex::env<>>);
  static_assert(
      std::is_same_v<ex::completion_signatures_of_t<S, Environment>,
                     ex::completion_signatures<set_value_t(int, std::unique_ptr<int>, int, std::inplace_stop_token)>>);
  int calls = 0;
  auto op   = ex::connect(std::move(sender), Receiver{calls});
  static_assert(!std::is_move_constructible_v<decltype(op)>);
  assert(calls == 0);
  ex::start(op);
  assert(calls == 1);
}

#ifndef TEST_HAS_NO_EXCEPTIONS
struct Throws {
  Throws() = default;
  Throws(const Throws&) { throw 42; }
};

struct ErrorSender : Sender<set_error_t(Throws&)> {
  template <class R>
  struct Operation {
    using operation_state_concept = ex::operation_state_tag;
    R rcvr;
    void start() & noexcept {
      Throws error;
      ex::set_error(std::move(rcvr), error);
    }
  };

  template <class R>
  auto connect(R rcvr) const noexcept {
    return Operation<R>{std::move(rcvr)};
  }
};

struct ErrorReceiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  void set_value(Throws&&) && noexcept { assert(false); }
  void set_error(Throws&&) && noexcept { assert(false); }
  void set_error(std::exception_ptr error) && noexcept {
    try {
      std::rethrow_exception(error);
    } catch (int n) {
      result += n;
    }
  }
};

template <class Tag, class Child>
void test_exception(Child child) {
  const auto sender = ex::when_all(ex::just(), child);
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype((sender)), ex::env<>>,
                               ex::completion_signatures<Tag(Throws), set_error_t(std::exception_ptr)>>);
  int result = 0;
  auto op    = ex::connect(sender, ErrorReceiver{result});
  ex::start(op);
  assert(result == 42);
}
#endif

int main(int, char**) {
  test_values();
#ifndef TEST_HAS_NO_EXCEPTIONS
  Throws value;
  test_exception<set_value_t>(ex::just() | ex::then([&]() noexcept -> Throws& { return value; }));
  test_exception<set_error_t>(ErrorSender{});
#endif
  return 0;
}
