//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.adapt.obj] sender_adaptor_closure

#include <execution>

#include <cassert>
#include <concepts>
#include <utility>

namespace ex = std::execution;

template <class T>
concept CanDerive = requires { typename ex::sender_adaptor_closure<T>; };

struct Incomplete;
union Union;

static_assert(CanDerive<Incomplete>);
static_assert(!CanDerive<const Incomplete>);
static_assert(!CanDerive<volatile Incomplete>);
static_assert(!CanDerive<Incomplete&>);
static_assert(!CanDerive<Union>);
static_assert(!CanDerive<int>);

template <class Left, class Right>
concept CanPipe = requires(Left&& left, Right&& right) { std::forward<Left>(left) | std::forward<Right>(right); };

struct Sender {
  using sender_concept = ex::sender_tag;
  int value;
};

struct Identity : ex::sender_adaptor_closure<Identity> {
  template <ex::sender Sndr>
  constexpr Sndr&& operator()(Sndr&& sndr) const noexcept {
    return std::forward<Sndr>(sndr);
  }
};

struct Callable {
  Sender operator()(Sender) const;
};
struct Private : private ex::sender_adaptor_closure<Private>, Callable {};
struct WrongBase : ex::sender_adaptor_closure<Identity>, Callable {};
struct Multiple : ex::sender_adaptor_closure<Multiple>, ex::sender_adaptor_closure<Identity>, Callable {};
struct Ambiguous;
struct Left : ex::sender_adaptor_closure<Ambiguous> {};
struct Right : ex::sender_adaptor_closure<Ambiguous> {};
struct Ambiguous : Left, Right, Callable {};
struct Both : ex::sender_adaptor_closure<Both>, Callable {
  using sender_concept = ex::sender_tag;
};
struct WrongResult : ex::sender_adaptor_closure<WrongResult> {
  int operator()(Sender) const;
};
struct WrongArgument : ex::sender_adaptor_closure<WrongArgument> {
  Sender operator()(int) const;
};

static_assert(!CanPipe<int, Identity>);
static_assert(!CanPipe<Sender, Callable>);
static_assert(!CanPipe<Sender, Private>);
static_assert(!CanPipe<Sender, WrongBase>);
static_assert(!CanPipe<Sender, Multiple>);
static_assert(!CanPipe<Sender, Ambiguous>);
static_assert(!CanPipe<Sender, Both>);
static_assert(!CanPipe<Identity, Both>);
static_assert(std::same_as<decltype(Both{} | Identity{}), Both&&>);
static_assert(!CanPipe<Sender, WrongResult>);
static_assert(!CanPipe<Sender, WrongArgument>);
static_assert(CanPipe<Identity, WrongArgument>);
static_assert(!CanPipe<Sender, decltype(Identity{} | WrongArgument{})>);
static_assert(!CanPipe<Sender, decltype(Identity{} | WrongResult{})>);

// A direct call uses the nested call pattern, even for non-sender overloads.
struct Overloaded : ex::sender_adaptor_closure<Overloaded> {
  constexpr Sender operator()(Sender s) const noexcept { return s; }
  constexpr Sender operator()(int i) const noexcept { return {i}; }
};

static_assert(std::same_as<decltype((Overloaded{} | Identity{})(42)), Sender&&>);
static_assert((Overloaded{} | Overloaded{})(42).value == 42);
static_assert(!CanPipe<int, decltype(Overloaded{} | Identity{})>);
static_assert(std::invocable<decltype(Identity{} | WrongResult{}), Sender>);
static_assert(std::invocable<decltype(WrongResult{} | WrongArgument{}), Sender>);

using Composed = decltype(Identity{} | Identity{});
static_assert(std::same_as<decltype(std::declval<Sender&>() | Identity{}), Sender&>);
static_assert(std::same_as<decltype(std::declval<const Sender&>() | std::declval<Composed&>()), const Sender&>);
static_assert(std::same_as<decltype(Sender{} | std::declval<const Composed>()), Sender&&>);
static_assert(std::same_as<decltype(std::declval<const Sender>() | std::declval<Composed>()), const Sender&&>);

struct Digit : ex::sender_adaptor_closure<Digit> {
  int digit;
  constexpr Sender operator()(Sender s) const noexcept { return {10 * s.value + digit}; }
};

struct Category : ex::sender_adaptor_closure<Category> {
  constexpr Sender operator()(Sender s) & noexcept { return Digit{{}, 1}(s); }
  constexpr Sender operator()(Sender s) const& { return Digit{{}, 2}(s); }
  constexpr Sender operator()(Sender s) && { return Digit{{}, 3}(s); }
  constexpr Sender operator()(Sender s) const&& noexcept { return Digit{{}, 4}(s); }
};

struct CopyOnly : ex::sender_adaptor_closure<CopyOnly> {
  CopyOnly() = default;
  explicit constexpr CopyOnly(const CopyOnly&) noexcept(false) {}
  CopyOnly(CopyOnly&&) = delete;
  constexpr Sender operator()(Sender s) const noexcept { return {s.value + 1}; }
};

struct MoveOnly : ex::sender_adaptor_closure<MoveOnly> {
  MoveOnly()           = default;
  MoveOnly(MoveOnly&&) = default;

  constexpr Sender operator()(Sender s) && noexcept { return {s.value + 1}; }
};

static_assert(CanPipe<CopyOnly&, Identity>);
static_assert(!CanPipe<CopyOnly, Identity>);
static_assert(!CanPipe<MoveOnly&, Identity>);
static_assert(!CanPipe<Identity, MoveOnly&>);
static_assert(!CanPipe<Sender, MoveOnly&>);
static_assert(!CanPipe<Sender, decltype(MoveOnly{} | Identity{})&>);
static_assert(!CanPipe<Sender, decltype(Identity{} | MoveOnly{})&>);
static_assert(!noexcept(std::declval<CopyOnly&>() | Identity{}));
static_assert(!noexcept(Identity{} | std::declval<CopyOnly&>()));
static_assert(noexcept(MoveOnly{} | MoveOnly{}));

constexpr bool test() {
  Sender s{1};
  Digit two{{}, 2};
  Digit three{{}, 3};
  auto pipeline = two | three;
  two.digit = three.digit = 0;
  assert(pipeline(s).value == 123);
  assert((s | pipeline).value == 123);
  assert((s | pipeline | Digit{{}, 4}).value == 1234);
  assert((s | (pipeline | Digit{{}, 4})).value == 1234);
  assert((s | (MoveOnly{} | MoveOnly{})).value == 3);
  CopyOnly copy;
  assert((s | (copy | copy)).value == 3);
  assert(&(s | (Identity{} | Identity{})) == &s);

  Category c;
  static_assert(noexcept(s | c));
  static_assert(!noexcept(s | std::as_const(c)));
  assert((s | c).value == 11);
  assert((s | std::as_const(c)).value == 12);
  assert((s | std::move(c)).value == 13);
  assert((s | std::move(std::as_const(c))).value == 14);

  auto cats = c | c;
  static_assert(noexcept(s | cats));
  static_assert(!noexcept(s | std::as_const(cats)));
  static_assert(!noexcept(s | std::move(cats)));
  static_assert(noexcept(s | std::move(std::as_const(cats))));
  assert((s | cats).value == 111);
  assert((s | std::as_const(cats)).value == 122);
  assert((s | std::move(cats)).value == 133);
  assert((s | std::move(std::as_const(cats))).value == 144);

  return true;
}

int main(int, char**) {
  test();
  static_assert(test());
  return 0;
}
