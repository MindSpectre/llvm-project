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

// [exec.prop], [exec.env], [exec.get.env]

#include <cassert>
#include <concepts>
#include <execution>
#include <functional>
#include <type_traits>
#include <utility>

namespace ex = std::execution;

struct Tag {
  template <class Env>
  constexpr decltype(auto) operator()(const Env& e) const noexcept {
    return e.query(*this);
  }
};

struct OtherTag {};

struct StatefulTag {
  int id;
};

struct NonDefaultTag {
  NonDefaultTag() = delete;
};

struct Child {
  int value;

  constexpr int query(StatefulTag q, int& i) const noexcept { return value + q.id + i; }
  constexpr int query(NonDefaultTag) const noexcept { return value; }
};

struct Fallback {
  constexpr int query(StatefulTag, int&& i) const { return i; }
  constexpr short query(StatefulTag, int&) const { return -1; }
};

struct Owner {
  Child child;
  void get_env() & = delete;
  constexpr const Child& get_env() const& noexcept { return child; }
};

struct MutableOnly {
  Child get_env() noexcept;
};

struct Immovable {
  Immovable()            = default;
  Immovable(Immovable&&) = delete;
};

struct MakeImmovable {
  operator Immovable() && { return {}; }
};

struct MoveOnly {
  MoveOnly()           = default;
  MoveOnly(MoveOnly&&) = default;
};

struct ThrowingDestructor {
  ~ThrowingDestructor() noexcept(false);
};

template <class T>
concept CanStore = requires { typename ex::env<T>; };

template <class Env, class Q, class... Args>
concept HasQuery = requires(const Env& e, Q q, Args&&... args) { e.query(q, std::forward<Args>(args)...); };

struct Extended : ex::env<> {
  using ex::env<>::query;
  int query(int) const;
};

using Prop = ex::prop<Tag, int>;
using Env  = ex::env<Child, Prop>;

static_assert(!CanStore<ThrowingDestructor>);
static_assert(!std::is_default_constructible_v<ex::env<Child, Child, Child, Child&>>);
static_assert(!HasQuery<ex::env<>, Tag>);
static_assert(HasQuery<Extended, int>);
static_assert(!HasQuery<Extended, Tag>);
static_assert(!HasQuery<Env, OtherTag>);
static_assert(!HasQuery<Env, NonDefaultTag>);
static_assert(!HasQuery<Env, StatefulTag, int>);
static_assert(HasQuery<Env, StatefulTag, int&>);

static_assert(!std::is_copy_assignable_v<Prop>);
static_assert(!std::is_move_assignable_v<Prop>);
static_assert(!std::is_copy_assignable_v<ex::env<>>);
static_assert(!std::is_move_assignable_v<ex::env<Child>>);
static_assert(!std::is_copy_assignable_v<ex::env<Child, Child>>);
static_assert(std::move_constructible<ex::prop<Tag, MoveOnly>>);
static_assert(std::move_constructible<ex::env<MoveOnly>>);

static_assert(std::is_nothrow_invocable_v<ex::get_env_t, Owner>);
static_assert(std::same_as<ex::env_of_t<Owner&>, const Child&>);
static_assert(std::same_as<ex::env_of_t<Owner>, const Child&>);
static_assert(std::same_as<ex::env_of_t<MutableOnly&>, ex::env<>>);
static_assert(std::same_as<ex::env_of_t<int>, ex::env<>>);

constexpr bool test() {
  Owner owner{{7}};
  assert(&ex::get_env(owner) == &owner.child);
  assert(&ex::get_env(std::move(owner)) == &owner.child);
  auto empty = ex::get_env(0);
  static_assert(std::same_as<decltype(empty), ex::env<>>);

  auto p = ex::prop(Tag{}, 42);
  static_assert(std::same_as<decltype(p), Prop>);
  static_assert(std::same_as<decltype(p.query(Tag{})), const int&>);
  static_assert(noexcept(p.query(Tag{}, 1, 2)));
  assert(p.query(Tag{}, 1, 2) == 42);

  int x    = 10;
  auto ref = ex::prop{Tag{}, std::ref(x)};
  static_assert(std::same_as<decltype(ref), ex::prop<Tag, int&>>);
  static_assert(std::same_as<decltype(ref.query(Tag{})), int&>);
  assert(&ref.query(Tag{}) == &x);

  auto joined = ex::env{Child{1}, std::cref(p), p};
  static_assert(std::same_as<decltype(joined), ex::env<Child, const Prop&, Prop>>);
  assert(&joined.query(Tag{}) == &p.query(Tag{}));
  auto nested = ex::env{std::ref(ref), joined};
  assert(&nested.query(Tag{}) == &x);

  auto e = ex::env{Child{2}, Child{3}, Fallback{}};
  static_assert(noexcept(e.query(StatefulTag{}, x)));
  static_assert(!noexcept(e.query(StatefulTag{}, 1)));
  static_assert(std::same_as<decltype(e.query(StatefulTag{}, x)), int>);
  assert(e.query(StatefulTag{5}, x) == 17);
  assert(e.query(StatefulTag{}, 8) == 8);

  // Each child accepts its own braced initializer.
  ex::env<Child, Child> pair{{1}, {2}};
  assert(pair.query(StatefulTag{}, x) == 11);
  ex::env<Child, Child, Child, Prop> four{{1}, {2}, {3}, {Tag{}, 42}};
  assert(four.query(Tag{}) == 42);

  auto seven = ex::env{Child{1}, Child{2}, Child{3}, Child{4}, Child{5}, Child{6}, std::cref(p)};
  static_assert(noexcept(seven.query(Tag{})));
  assert(&seven.query(Tag{}) == &p.query(Tag{}));

  ex::env<Child, Child, Child, Child, Child, Child, Child, Child, Child, Prop> ten{};
  assert(ten.query(Tag{}) == 0);

  auto immovable = ex::env{ex::prop{Tag{}, Immovable{}}};
  assert(&immovable.query(Tag{}) == &Tag{}(immovable));
  return true;
}

int main(int, char**) {
  [[maybe_unused]] ex::prop<Tag, Immovable> converted{Tag{}, MakeImmovable{}};
  [[maybe_unused]] ex::env<Immovable, Immovable> children{MakeImmovable{}, MakeImmovable{}};
  assert(test());
  static_assert(test());
  return 0;
}
