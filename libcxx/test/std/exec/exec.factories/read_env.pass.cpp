//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.read.env] read_env

#include <cassert>
#include <exception>
#include <execution>
#include <memory>
#include <type_traits>
#include <utility>

#include "test_macros.h"

namespace ex = std::execution;

struct Read {
  template <class Env>
  constexpr auto operator()(const Env& env) const noexcept -> decltype(env.query(*this)) {
    return env.query(*this);
  }
};

struct Void {
  void operator()(const auto&) const noexcept {}
};

struct NoDefault {
  NoDefault() = delete;
  int operator()(const auto&) const;
};

struct Immovable {
  Immovable(Immovable&&) = delete;
};

using Factory = decltype(ex::read_env);
using Sender  = decltype(ex::read_env(Read{}));
using Prop    = ex::prop<Read, int>;

static_assert(!std::is_invocable_v<Factory>);
static_assert(!std::is_invocable_v<Factory, Read, Read>);
static_assert(!std::is_invocable_v<Factory, Immovable>);
static_assert(std::is_same_v<ex::tag_of_t<Sender>, std::decay_t<Factory>>);
static_assert(ex::dependent_sender<Sender>);
static_assert(!ex::sender_in<Sender>);
static_assert(!ex::sender_in<Sender, ex::env<>>);
static_assert(!ex::sender_in<decltype(ex::read_env(Void{})), ex::env<>>);
static_assert(!ex::sender_in<decltype(ex::read_env(std::declval<NoDefault>())), ex::env<>>);
static_assert(std::is_same_v<ex::completion_signatures_of_t<const Sender&, Prop>,
                             ex::completion_signatures<ex::set_value_t(const int&)>>);

struct Scheduler {
  using scheduler_concept = ex::scheduler_tag;
  int id;
  constexpr auto schedule() const noexcept { return ex::just(); }
  constexpr ex::forward_progress_guarantee query(ex::get_forward_progress_guarantee_t) const noexcept {
    return ex::forward_progress_guarantee::weakly_parallel;
  }
  bool operator==(const Scheduler&) const = default;
};

struct Domain {};
struct Env {
  int& calls;
  int value;
  constexpr Scheduler query(ex::get_scheduler_t) const noexcept { return Scheduler{value}; }
  constexpr Domain query(ex::get_domain_t) const noexcept { return {}; }
};

struct Query {
  constexpr const int& operator()(const Env& env) const noexcept {
    ++env.calls;
    return env.value;
  }

  constexpr std::unique_ptr<int> operator()(Env&& env) const {
    ++env.calls;
    return std::make_unique<int>(env.value);
  }
};

using QuerySender = decltype(ex::read_env(Query{}));
static_assert(std::is_same_v<ex::completion_signatures_of_t<QuerySender, const Env&>,
                             ex::completion_signatures<ex::set_value_t(const int&)>>);
static_assert(std::is_same_v<
              ex::completion_signatures_of_t<QuerySender, Env>,
              ex::completion_signatures<ex::set_value_t(std::unique_ptr<int>), ex::set_error_t(std::exception_ptr)>>);

struct BorrowingReceiver {
  using receiver_concept = ex::receiver_tag;
  const Env& env;
  int& result;

  constexpr const Env& get_env() const noexcept { return env; }
  constexpr void set_value(const int& i) && noexcept {
    assert(&i == &env.value);
    result += i;
  }
};

struct TemporaryReceiver {
  using receiver_concept = ex::receiver_tag;
  int& result;

  constexpr Prop get_env() const noexcept { return {Read{}, 42}; }
  constexpr void set_value(const int& i) && noexcept { result += i; }
};

struct ValueReceiver {
  using receiver_concept = ex::receiver_tag;
  Env env;
  int& result;

  constexpr Env get_env() const noexcept { return env; }
  constexpr void set_value(std::unique_ptr<int> value) && noexcept { result += *value; }
  void set_error(std::exception_ptr) && noexcept { assert(false); }
};

// A query should normally be consistent across value categories. Exercise
// CHECK-TYPES and SET-VALUE separately by selecting different overloads.
template <bool Nothrow>
struct VoidOnTemporary {
  int operator()(const Env&) const noexcept;
  constexpr void operator()(Env&& env) const noexcept(Nothrow) { ++env.calls; }
};

struct EmptyReceiver {
  using receiver_concept = ex::receiver_tag;
  int& calls;
  int& result;

  constexpr Env get_env() const noexcept { return {calls, 0}; }
  constexpr void set_value() && noexcept {
    assert(calls == 1);
    ++result;
  }
};

constexpr bool test_void_on_temporary() {
  int calls   = 0;
  int result  = 0;
  auto sender = ex::read_env(VoidOnTemporary<true>{});
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(sender), Env>,
                               ex::completion_signatures<ex::set_value_t()>>);
  using Throwing = decltype(ex::read_env(VoidOnTemporary<false>{}));
  static_assert(std::is_same_v<ex::completion_signatures_of_t<Throwing, Env>,
                               ex::completion_signatures<ex::set_value_t(), ex::set_error_t(std::exception_ptr)>>);
  auto op = ex::connect(sender, EmptyReceiver{calls, result});
  assert(calls == 0 && result == 0);
  ex::start(op);
  assert(calls == 1 && result == 1);
  return true;
}

constexpr bool test() {
  int result = 0;
  int calls  = 0;
  Env env{calls, 11};
  const auto sender = ex::read_env(Query{});
  auto attrs        = ex::get_env(sender);
  assert(ex::get_completion_scheduler<ex::set_value_t>(attrs, env) == Scheduler{11});
  assert(ex::get_completion_scheduler<ex::set_error_t>(attrs, Env{calls, 22}) == Scheduler{22});
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<ex::set_value_t>(attrs, env)), Domain>);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<ex::set_error_t>(attrs, Env{calls, 22})), Domain>);
  static_assert(!std::is_invocable_v<ex::get_completion_domain_t<ex::set_error_t>, decltype(attrs), const Env&>);
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<ex::set_error_t>, decltype(attrs), const Env&>);
  static_assert(!std::is_invocable_v<ex::get_completion_domain_t<ex::set_stopped_t>, decltype(attrs), Env>);
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<ex::set_stopped_t>, decltype(attrs), Env>);

  auto borrowed = ex::connect(sender, BorrowingReceiver{env, result});
  auto by_value = ex::connect(sender, ValueReceiver{env, result});
  assert(calls == 0 && result == 0);
  env.value = 7;
  ex::start(borrowed);
  assert(calls == 1 && result == 7);
  ex::start(by_value);
  assert(calls == 2 && result == 18);

  // The reference returned by the query must remain valid until set_value returns.
  auto temporary = ex::connect(ex::read_env(Read{}), TemporaryReceiver{result});
  ex::start(temporary);
  assert(result == 60);
  return true;
}

#ifndef TEST_HAS_NO_EXCEPTIONS
struct ErrorReceiver {
  using receiver_concept = ex::receiver_tag;
  int& result;

  void set_value(int) && noexcept { assert(false); }
  void set_error(std::exception_ptr error) && noexcept {
    try {
      std::rethrow_exception(error);
    } catch (int i) {
      result += i;
    }
  }
};

void test_throwing() {
  int result  = 0;
  auto sender = ex::read_env([](const auto&) -> int { throw 13; });
  static_assert(ex::dependent_sender<decltype(sender)>);
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(sender), ex::env<>>,
                               ex::completion_signatures<ex::set_value_t(int), ex::set_error_t(std::exception_ptr)>>);
  auto op = ex::connect(sender, ErrorReceiver{result});
  assert(result == 0);
  ex::start(op);
  assert(result == 13);
}
#endif

int main(int, char**) {
  static_assert(test_void_on_temporary());
  test_void_on_temporary();
  static_assert(test());
  test();
#ifndef TEST_HAS_NO_EXCEPTIONS
  test_throwing();
#endif
  return 0;
}
