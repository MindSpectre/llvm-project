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

// [exec.snd.concepts]

#include <execution>
#include <concepts>
#include <cstddef>
#include <tuple>
#include <type_traits>

namespace ex = std::execution;

struct Sender {
  using sender_concept = ex::sender_tag;
};

struct DerivedTag {
  struct sender_concept : ex::sender_tag {};

  template <class Promise>
  auto as_awaitable(Promise&) {
    static_assert(false, "a tagged sender must not instantiate the awaitable fallback");
  }
};

struct PrivateTag {
  struct sender_concept : private ex::sender_tag {};
};

struct WrongTag {
  using sender_concept = ex::receiver_tag;
};

struct MoveOnly : Sender {
  MoveOnly(MoveOnly&&) noexcept(false);
};

struct Immovable : Sender {
  Immovable(Immovable&&) = delete;
};

struct OptIn {};
struct OptOut : Sender {};

template <>
inline constexpr bool std::execution::enable_sender<OptIn> = true;
template <>
inline constexpr bool std::execution::enable_sender<OptOut> = false;

static_assert(ex::enable_sender<Sender>);
static_assert(!ex::enable_sender<Sender&>);
static_assert(ex::sender<Sender>);
static_assert(ex::sender<const Sender&>);
static_assert(ex::sender<DerivedTag>);
static_assert(!ex::sender<PrivateTag>);
static_assert(!ex::sender<WrongTag>);
static_assert(ex::sender<MoveOnly>);
static_assert(ex::sender<MoveOnly&&>);
static_assert(!ex::sender<MoveOnly&>);
static_assert(!ex::sender<Immovable>);
static_assert(ex::sender<const OptIn&>);
static_assert(!ex::sender<OptOut>);
static_assert(!ex::sender<void>);
static_assert(!ex::sender<int>);

struct Tag {};

struct Two : Sender {
  const Tag& tag;
  int data;
};

struct Many : Sender {
  Tag tag;
  int data;
  Sender child1, child2;
};

struct One : Sender {
  Tag tag;
};

class Private : public Sender {
  [[maybe_unused]] Tag tag;
  [[maybe_unused]] int data;
};

struct Mixed : One {
  int data;
};

template <class T>
concept HasTag = requires { typename ex::tag_of_t<T>; };

static_assert(std::same_as<ex::tag_of_t<Two>, Tag>);
static_assert(std::same_as<ex::tag_of_t<const Many&>, Tag>);
static_assert(!HasTag<Sender>);
static_assert(!HasTag<One>);
static_assert(!HasTag<Private>);
static_assert(!HasTag<Mixed>);
static_assert(!HasTag<int>);

template <class Result>
struct TupleSender : Sender {
  template <std::size_t>
  Result get() const;

  template <std::size_t>
  friend auto get(TupleSender) {
    static_assert(false, "a member get must suppress ADL even if its result cannot initialize a binding");
  }
};

template <class T>
struct std::tuple_size<TupleSender<T>> : std::integral_constant<std::size_t, 2> {};

template <std::size_t I, class T>
struct std::tuple_element<I, TupleSender<T>> {
  using type = Tag;
};

static_assert(std::same_as<ex::tag_of_t<const TupleSender<Tag>&>, Tag>);
static_assert(!HasTag<TupleSender<int>>);
static_assert(!HasTag<TupleSender<void>>);
