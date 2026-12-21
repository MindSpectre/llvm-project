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

// [exec.snd.transform], [exec.getcomplsigs]

#include <cassert>
#include <concepts>
#include <execution>
#include <tuple>
#include <utility>
#include <variant>

namespace ex = std::execution;

struct Stored {
  using sender_concept = ex::sender_tag;

  template <class Self, class E>
    requires std::same_as<Self, const Stored&>
  static consteval ex::completion_signatures<ex::set_value_t()> get_completion_signatures() {
    return {};
  }
};

struct StartDomain;
struct Env {
  int offset;
  Stored stored = {};
  StartDomain query(ex::get_domain_t) const noexcept;
};

template <class D>
struct Attributes {
  D query(ex::get_completion_domain_t<>, const Env&) const noexcept;
};

template <int I, class D = ex::default_domain>
struct Sender {
  using sender_concept = ex::sender_tag;
  int value;
  Attributes<D> get_env() const noexcept;
};

using Signatures = ex::completion_signatures<ex::set_value_t(int), ex::set_error_t(long), ex::set_stopped_t()>;

struct Final {
  using sender_concept = ex::sender_tag;
  int value;

  template <class Self, class E>
    requires std::same_as<Self, Final> && std::same_as<E, Env>
  static consteval Signatures get_completion_signatures() {
    return {};
  }
};

struct Second {
  static constexpr Sender<2> transform_sender(ex::set_value_t, Sender<1, Second>&& s, const Env&) noexcept {
    return {s.value * 2};
  }
};

struct First;

struct CountMoves {
  using sender_concept = ex::sender_tag;
  int* moves;
  Attributes<First> get_env() const noexcept;

  constexpr CountMoves(int* p) noexcept : moves(p) {}
  constexpr CountMoves(CountMoves&& other) noexcept(false) : moves(other.moves) { ++*moves; }
};

struct First {
  static constexpr CountMoves transform_sender(ex::set_value_t, CountMoves&& s, const Env&) noexcept {
    return CountMoves(s.moves);
  }

  static constexpr Sender<7, First> transform_sender(ex::set_value_t, Sender<6, First>&& s, const Env&) noexcept {
    return {s.value};
  }

  static constexpr const Sender<7, First>&
  transform_sender(ex::set_value_t, Sender<7, First>&& s, const Env&) noexcept {
    return s;
  }

  static constexpr Sender<1, Second> transform_sender(ex::set_value_t, Sender<0, First>& s, const Env& env) noexcept {
    return {s.value + env.offset};
  }
};

template <int N>
struct Borrowed {
  using sender_concept = ex::sender_tag;
  int* ptr;
  int value;
};

struct StartDomain {
  template <int N>
  static constexpr auto transform_sender(ex::start_t, Borrowed<N>&& s, const Env&) noexcept {
    if constexpr (N == 0)
      return Borrowed<0>{nullptr, *s.ptr};
    else
      return Borrowed<N - 1>{s.ptr ? s.ptr : &s.value, 0};
  }

  static constexpr Final transform_sender(ex::start_t, CountMoves, const Env&) noexcept { return {}; }

  static constexpr const Stored& transform_sender(ex::start_t, Stored&&, const Env& env) noexcept { return env.stored; }

  static constexpr Sender<7, First> transform_sender(ex::start_t, const Sender<7, First>& s, const Env&) noexcept {
    return s;
  }

  static constexpr Sender<7, First> transform_sender(ex::start_t, Sender<7, First>&&, const Env&) noexcept {
    return {-1};
  }

  static constexpr Sender<3, First> transform_sender(ex::start_t, Sender<2>&& s, const Env&) noexcept {
    return {s.value + 3};
  }

  static constexpr Final transform_sender(ex::start_t, Sender<3, First>&& s, const Env&) noexcept {
    return {s.value * 4};
  }

  static constexpr Sender<4> transform_sender(ex::start_t, Sender<4>&& s, const Env&) { return {s.value + 1}; }

  static constexpr const Sender<5>& transform_sender(ex::start_t, Sender<5>& s, const Env&) noexcept { return s; }
};

using Input = Sender<0, First>;
static_assert(ex::dependent_sender<Input&>);
static_assert(!ex::sender_in<Input&>);
static_assert(!ex::sender_in<Input&, ex::env<>>);
static_assert(ex::sender_in<Input&, Env>);
static_assert(std::same_as<ex::completion_signatures_of_t<Input&, Env>, Signatures>);
static_assert(std::same_as<ex::value_types_of_t<Input&, Env>, std::variant<std::tuple<int>>>);
static_assert(std::same_as<ex::error_types_of_t<Input&, Env>, std::variant<long>>);
static_assert(ex::sends_stopped<Input&, Env>);

struct Tag {
  static constexpr Sender<4> transform_sender(ex::set_value_t, auto&& s, const Env&) noexcept { return {s.value * 5}; }
};

struct Tagged {
  using sender_concept = ex::sender_tag;
  Tag tag;
  int value;
  Attributes<First> get_env() const noexcept;
};

template <class S>
concept Transforms = requires { ex::transform_sender(std::declval<S>(), Env{}); };
static_assert(!Transforms<int>);

constexpr bool test() {
  Input s{1};
  static_assert(noexcept(ex::transform_sender(s, Env{})));
  static_assert(std::same_as<decltype(ex::transform_sender(s, Env{})), Final>);
  assert(ex::transform_sender(s, Env{2}).value == 36);

  // First has no matching overload. The sender's tag handles the first step.
  static_assert(!noexcept(ex::transform_sender(Tagged{}, Env{})));
  assert(ex::transform_sender(Tagged{{}, 3}, Env{}).value == 16);

  // A prvalue from the completion domain directly initializes the by-value parameter.
  int moves = 0;
  static_assert(noexcept(ex::transform_sender(CountMoves(&moves), Env{})));
  ex::transform_sender(CountMoves(&moves), Env{});
  assert(moves == 0);

  // The final reference can refer to storage independent of the intermediate sender.
  Env env{};
  static_assert(std::same_as<decltype(ex::transform_sender(Stored{}, env)), const Stored&>);
  static_assert(
      std::same_as<ex::completion_signatures_of_t<Stored, Env>, ex::completion_signatures<ex::set_value_t()>>);
  assert(&ex::transform_sender(Stored{}, env) == &env.stored);

  // Keep the temporary alive while the start domain reads it through a const reference.
  assert(ex::transform_sender(Sender<6, First>{8}, Env{}).value == 8);

  // A sender returned by value can still borrow from an earlier temporary.
  assert(ex::transform_sender(Borrowed<1>{nullptr, 42}, Env{}).value == 42);
  assert(ex::transform_sender(Borrowed<20>{nullptr, 43}, Env{}).value == 43);

  Sender<5> borrowed{4};
  static_assert(std::same_as<decltype(ex::transform_sender(borrowed, Env{})), const Sender<5>&>);
  assert(&ex::transform_sender(borrowed, Env{}) == &borrowed);
  assert(&ex::transform_sender(borrowed, ex::env<>{}) == &borrowed);
  static_assert(std::same_as<decltype(ex::transform_sender(Sender<5>{}, Env{})), Sender<5>>);
  return true;
}

int main(int, char**) {
  assert(test());
  static_assert(test());
  return 0;
}
