//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.snd.expos] Shared sender and operation machinery.

#include <cassert>
#include <execution>
#include <memory>
#include <type_traits>
#include <utility>

#include "test_macros.h"

namespace ex     = std::execution;
using Signatures = ex::completion_signatures<ex::set_value_t(int), ex::set_error_t(int), ex::set_stopped_t()>;

struct Query : std::forwarding_query_t {};
struct Hidden {
  static constexpr bool query(std::forwarding_query_t) noexcept { return false; }
};

struct Environment {
  int value;
  constexpr explicit Environment(int n) : value(n) {}
  Environment(Environment&&) = delete;
  constexpr const int& query(Query) const noexcept { return value; }
  constexpr int query(Query, int&& offset) const { return value + offset; }
  constexpr int query(Hidden) const noexcept { return 0; }
};

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& result;

  constexpr Environment get_env() const noexcept { return Environment(10); }
  constexpr void set_value(int i) && noexcept { result = i; }
  constexpr void set_error(int i) && noexcept { result = -i; }
  constexpr void set_stopped() && noexcept { result = -1; }
};

struct Borrower : Receiver {
  Environment& env;
  constexpr const Environment& get_env() const noexcept { return env; }
};

struct XvalueBorrower : Receiver {
  Environment& env;
  constexpr const Environment&& get_env() const noexcept { return std::move(env); }
};

struct MoveOnly {
  constexpr MoveOnly()           = default;
  constexpr MoveOnly(MoveOnly&&) = default;
};

struct Source {};
struct Pass {};
struct Sum {};
struct Custom {};

template <>
struct ex::__impls_for<Source> : ex::__default_impls {
  template <class, class...>
  static consteval auto __get_completion_signatures() {
    return Signatures{};
  }

  static constexpr auto __get_attrs = [](const int& data) noexcept { return Environment(data); };

  static constexpr auto __start = [](int& data, auto& rcvr) noexcept {
    auto env = ex::get_env(rcvr);
    static_assert(!ex::__can_query<decltype(env), Hidden>);
    static_assert(noexcept(env.query(Query{})));
    static_assert(!noexcept(env.query(Query{}, 1)));
    assert(env.query(Query{}, 1) == env.query(Query{}) + 1);
    if (data > 0)
      ex::set_value(std::move(rcvr), data + env.query(Query{}));
    else if (data < 0)
      ex::set_error(std::move(rcvr), -data);
    else
      ex::set_stopped(std::move(rcvr));
  };
};

template <>
struct ex::__impls_for<Pass> : ex::__default_impls {
  template <class S, class... Env>
  static consteval auto __get_completion_signatures() {
    return ex::get_completion_signatures<ex::__child_type<S>, ex::__fwd_env_t<Env>...>();
  }
};

template <>
struct ex::__impls_for<Sum> : ex::__default_impls {
  template <class, class...>
  static consteval auto __get_completion_signatures() {
    return Signatures{};
  }

  struct State {
    constexpr State() : sum(0), count(0) {}
    State(State&&) = delete;
    int sum;
    int count;
  };

  static constexpr auto __get_state = [](auto&&, auto&) noexcept { return State{}; };

  static constexpr auto __complete = [](auto index, State& state, auto& rcvr, auto tag, auto... values) noexcept {
    assert(index.value == static_cast<unsigned>(state.count));
    if constexpr (std::is_same_v<decltype(tag), ex::set_value_t>)
      state.sum += (values + ...);
    else
      assert(false);
    if (++state.count == 2)
      ex::set_value(std::move(rcvr), state.sum);
  };
};

struct Unconnectable {
  using sender_concept = ex::sender_tag;
  template <class, class...>
  static consteval auto get_completion_signatures() {
    return Signatures{};
  }
};

template <class R>
struct CustomOp {
  using operation_state_concept = ex::operation_state_tag;
  R receiver;

  constexpr void start() & noexcept { ex::set_value(std::move(receiver), 7); }
};

template <>
struct ex::__impls_for<Custom> : ex::__impls_for<Pass> {
  static constexpr auto __connect = [](auto&&, auto rcvr) { return CustomOp{std::move(rcvr)}; };
};

constexpr bool test() {
  int result  = 0;
  auto source = ex::__make_sender(Source{}, 42);
  auto pass   = ex::__make_sender(Pass{}, 0, source);
  using S     = decltype(pass);
  static_assert(std::is_same_v<ex::tag_of_t<S>, Pass>);
  static_assert(std::is_same_v<ex::tag_of_t<const S&>, Pass>);
  static_assert(std::is_same_v<ex::__data_type<const S&>, const int&>);
  static_assert(std::is_same_v<ex::__child_type<S>, decltype(source)&&>);
  static_assert(std::is_same_v<ex::__child_type<S&>, decltype(source)&>);
  static_assert(std::is_same_v<ex::completion_signatures_of_t<S>, Signatures>);
  auto& [tag, data, child] = pass;
  assert(&child == &pass.get<2>());
  auto attrs = ex::get_env(pass);
  static_assert(!ex::__can_query<decltype(attrs), Hidden>);
  assert(attrs.query(Query{}) == 42);
  static_assert(noexcept(ex::connect(pass, Receiver{result})));
  auto op = ex::connect(pass, Receiver{result});
  static_assert(!std::is_move_constructible_v<decltype(op)>);
  static_assert(!std::is_copy_constructible_v<decltype(op)>);
  ex::start(op);
  assert(result == 52);

  auto move_only = ex::__make_sender(Pass{}, MoveOnly{}, source);
  static_assert(!ex::sender<decltype(move_only)&>);
  auto moved = ex::connect(std::move(move_only), Receiver{result});
  result     = 0;
  ex::start(moved);
  assert(result == 52);

  Environment env(12);
  auto borrowed = ex::connect(std::as_const(pass), Borrower{{result}, env});
  env.value     = 13;
  ex::start(borrowed);
  assert(result == 55);

  auto xvalue = ex::connect(pass, XvalueBorrower{{result}, env});
  env.value   = 14;
  ex::start(xvalue);
  assert(result == 56);

  for (int i : {-2, 0}) {
    auto signal = ex::connect(ex::__make_sender(Pass{}, 0, ex::__make_sender(Source{}, i)), Receiver{result});
    ex::start(signal);
    assert(result == (i == 0 ? -1 : i));
  }

  auto sum = ex::__make_sender(Sum{}, 0, source, ex::__make_sender(Source{}, 1));
  static_assert(std::is_same_v<ex::env_of_t<decltype(sum)>, ex::env<>>);
  auto multi = ex::connect(std::move(sum), Receiver{result});
  ex::start(multi);
  assert(result == 63);

  auto custom = ex::__make_sender(Custom{}, 0, Unconnectable{});
  static_assert(!noexcept(ex::connect(custom, Receiver{result})));
  auto other = ex::connect(custom, Receiver{result});
  static_assert(std::is_same_v<decltype(other), CustomOp<Receiver>>);
  ex::start(other);
  assert(result == 7);
  return true;
}

#ifndef TEST_HAS_NO_EXCEPTIONS
// Construction of the operation's allocator-aware state can fail during connect.
struct ThrowingData {
  using allocator_type = std::allocator<int>;
  ThrowingData()       = default;
  ThrowingData(const ThrowingData&, allocator_type) { throw 42; }
};

struct AllocatorReceiver : Receiver {
  auto get_env() const noexcept {
    return ex::env{Environment(10), ex::prop{std::get_allocator, std::allocator<int>{}}};
  }
};

void test_throwing_construction() {
  int result = 0;
  auto sndr  = ex::__make_sender(Pass{}, ThrowingData{}, ex::__make_sender(Source{}, 1));
  static_assert(!noexcept(ex::connect(sndr, AllocatorReceiver{{result}})));
  try {
    (void)ex::connect(sndr, AllocatorReceiver{{result}});
    assert(false);
  } catch (int error) {
    assert(error == 42);
  }
}
#endif

int main(int, char**) {
#ifndef TEST_HAS_NO_EXCEPTIONS
  test_throwing_construction();
#endif
  static_assert(test());
  test();
  return 0;
}
