//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.write.env] write_env

#include <cassert>
#include <exception>
#include <execution>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>

namespace ex = std::execution;

template <bool Forward>
struct Query {
  static constexpr bool query(std::forwarding_query_t) noexcept { return Forward; }

  template <class Env>
  constexpr auto operator()(const Env& env) const noexcept(noexcept(env.query(*this))) -> decltype(env.query(*this)) {
    return env.query(*this);
  }
};

using Forward = Query<true>;
using Local   = Query<false>;

struct Base {
  int value        = 42;
  constexpr Base() = default;
  Base(Base&&)     = delete;

  constexpr const int& query(Forward) const { return value; }
  constexpr int query(Local) const noexcept { return -1; }
};

using Adaptor = decltype(ex::write_env);
using Input   = decltype(ex::just());
static_assert(!std::is_invocable_v<Adaptor>);
static_assert(!std::is_invocable_v<Adaptor, int, ex::env<>>);
static_assert(!std::is_invocable_v<Adaptor, Input, Base>);
static_assert(!std::is_invocable_v<Adaptor, Input, int[2]>);
static_assert(!std::is_invocable_v<Adaptor, Input, int, int>);
static_assert(!std::is_invocable_v<Adaptor, std::unique_ptr<int>&>);
static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(ex::write_env(ex::just(1), ex::env<>{}))>,
                             ex::completion_signatures<ex::set_value_t(int)>>);

struct Borrowed {
  using receiver_concept = ex::receiver_tag;
  const Base& env;
  const int& expected;
  int& result;

  constexpr const Base& get_env() const noexcept { return env; }
  constexpr void set_value(const int& i) && noexcept {
    assert(&i == &expected);
    result += i;
  }
  void set_error(std::exception_ptr) && noexcept { assert(false); }
};

struct Temporary {
  using receiver_concept = ex::receiver_tag;
  int& result;
  constexpr Base get_env() const noexcept { return {}; }
  constexpr void set_value(const int& i) && noexcept { result += i; }
  void set_error(std::exception_ptr) && noexcept { assert(false); }
};

constexpr bool test() {
  Base base;
  int result        = 0;
  int value         = 5;
  auto input        = ex::read_env(Forward{});
  const auto sender = ex::write_env(input, ex::prop{Forward{}, std::ref(value)});
  static_assert(std::is_same_v<ex::tag_of_t<decltype(sender)>, std::decay_t<Adaptor>>);
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(sender)&, const Base&>,
                               ex::completion_signatures<ex::set_value_t(int&)>>);
  auto op = ex::connect(sender, Borrowed{base, value, result});
  value   = 7;
  assert(result == 0);
  ex::start(op);
  assert(result == 7);

  // Only forwarding queries reach the receiver. The written environment
  // itself must accept even non-forwarding queries.
  auto local = ex::read_env(Local{});
  static_assert(!ex::sender_in<decltype(ex::write_env(local, ex::env<>{})), const Base&>);
  auto bound    = ex::write_env(ex::prop{Local{}, std::ref(value)});
  auto nested   = local | bound | ex::write_env(ex::prop{Local{}, 18});
  auto local_op = ex::connect(nested, Borrowed{base, value, result});
  ex::start(local_op);
  assert(result == 14);

  auto fallback = input | ex::write_env(ex::env<>{});
  static_assert(!ex::sender_in<decltype(fallback), ex::env<>>);
  static_assert(
      std::is_same_v<ex::completion_signatures_of_t<decltype(fallback), const Base&>,
                     ex::completion_signatures<ex::set_value_t(const int&), ex::set_error_t(std::exception_ptr)>>);
  auto borrow = ex::connect(fallback, Borrowed{base, base.value, result});
  base.value  = 11;
  ex::start(borrow);
  assert(result == 25);

  // The query returns a reference into an immovable temporary environment.
  auto temporary = ex::connect(fallback, Temporary{result});
  ex::start(temporary);
  assert(result == 67);

  auto move_only = ex::write_env(ex::prop{Forward{}, std::make_unique<int>(2)});
  static_assert(!std::is_invocable_v<decltype(move_only)&, decltype(input)>);
  auto read    = input | std::move(move_only) | ex::then([](const auto& p) noexcept { return *p; });
  auto read_op = ex::connect(std::move(read), Temporary{result});
  ex::start(read_op);
  assert(result == 69);
  return true;
}

int main(int, char**) {
  static_assert(test());
  test();
  return 0;
}
