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

// [exec.snd.apply]

#include <cassert>
#include <concepts>
#include <execution>
#include <utility>

namespace ex = std::execution;

struct Sender {
  using sender_concept = ex::sender_tag;
  int value;
};

struct Tag {
  int offset = 2;

  constexpr int& apply_sender(Sender&& s, int& dest) const {
    dest = s.value + offset;
    return dest;
  }
};

struct Domain {
  int factor;

  constexpr int& apply_sender(Tag t, Sender&& s, int& dest) & noexcept {
    dest = s.value * factor + t.offset;
    return dest;
  }

  constexpr void apply_sender(int, Sender& s, int&& arg) & noexcept { s.value = arg; }
};

struct Empty {};

template <class Dom, class T, class S, class... Args>
concept Applies = requires { ex::apply_sender(Dom{}, T{}, std::declval<S>(), std::declval<Args>()...); };

static_assert(!Applies<Domain, Tag, Sender&, int&>);
static_assert(!Applies<Domain, Tag, Sender, int>);
static_assert(!Applies<Domain, Tag, Sender>);
static_assert(!Applies<Empty, int, Sender&, int>);
static_assert(!Applies<Domain, Tag, int, int&>);

constexpr bool test() {
  int dest = 0;
  static_assert(noexcept(ex::apply_sender(Domain{}, Tag{}, Sender{}, dest)));
  assert(&ex::apply_sender(Domain{3}, Tag{7}, Sender{5}, dest) == &dest);
  assert(dest == 17);

  static_assert(!noexcept(ex::apply_sender(Empty{}, Tag{}, Sender{}, dest)));
  assert(&ex::apply_sender(Empty{}, Tag{7}, Sender{5}, dest) == &dest);
  assert(dest == 7);

  Sender s{};
  static_assert(std::same_as<decltype(ex::apply_sender(Domain{}, 0, s, 3)), void>);
  ex::apply_sender(Domain{}, 0, s, 3);
  assert(s.value == 3);
  return true;
}

int main(int, char**) {
  assert(test());
  static_assert(test());
  return 0;
}
