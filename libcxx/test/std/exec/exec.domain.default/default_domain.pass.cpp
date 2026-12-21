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

// [exec.domain.default]

#include <cassert>
#include <concepts>
#include <execution>
#include <utility>

namespace ex = std::execution;

struct Plain {
  using sender_concept = ex::sender_tag;
  int value;
};

struct Tag {
  static constexpr Plain transform_sender(ex::set_value_t, auto&& sndr, const int& env) noexcept {
    return {sndr.value + env};
  }

  static constexpr int& apply_sender(Plain&& sndr, int& dest) {
    dest = sndr.value;
    return dest;
  }
};

struct Tagged {
  using sender_concept = ex::sender_tag;
  Tag tag;
  int value;
};

template <class T>
concept Applies = requires { ex::default_domain::apply_sender(T{}, Plain{}); };

static_assert(!Applies<Tag>);
static_assert(!Applies<int>);

constexpr bool test() {
  using D = ex::default_domain;
  Plain s{5};
  static_assert(std::same_as<decltype(D::transform_sender(ex::start, Plain{}, 0)), Plain>);
  static_assert(noexcept(D::transform_sender(ex::start, s, 0)));
  assert(&D::transform_sender(ex::start, s, 1) == &s);
  Tagged tagged{{}, 6};
  static_assert(noexcept(D::transform_sender(ex::set_value, tagged, 0)));
  assert(D::transform_sender(ex::set_value, tagged, 4).value == 10);
  assert(&D::transform_sender(ex::start, tagged, 0) == &tagged);
  int dest = 0;
  static_assert(!noexcept(D::apply_sender(Tag{}, Plain{}, dest)));
  assert(&D::apply_sender(Tag{}, std::move(s), dest) == &dest);
  assert(dest == 5);
  return true;
}

int main(int, char**) {
  assert(test());
  static_assert(test());
  return 0;
}
