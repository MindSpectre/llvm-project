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

// [exec.domain.indeterminate]

#include <cassert>
#include <concepts>
#include <execution>
#include <type_traits>

namespace ex = std::execution;

struct Sender {
  using sender_concept = ex::sender_tag;
  int value;
};

struct Tag {
  static constexpr Sender transform_sender(ex::set_value_t, auto&& sndr, const int& env) { return {sndr.value + env}; }
};

struct Tagged {
  using sender_concept = ex::sender_tag;
  Tag tag;
  int value;
};

struct First {
  static const Sender& transform_sender(ex::set_value_t, Tagged&&, const int&) noexcept;
};

struct Second {};
struct Third {};

template <class... Ts>
using Domain = ex::indeterminate_domain<Ts...>;

static_assert(std::same_as<std::common_type_t<Domain<>, First>, First>);
static_assert(std::same_as<std::common_type_t<First, Domain<>>, First>);
static_assert(std::same_as<std::common_type_t<Domain<>, Domain<>>, Domain<>>);
static_assert(std::same_as<std::common_type_t<Domain<First>, Second>, Domain<First, Second>>);
static_assert(std::same_as<std::common_type_t<Second, Domain<First>>, Domain<First, Second>>);
static_assert(std::same_as<std::common_type_t<Domain<First, Second>, const First&>, Domain<First, Second>>);
static_assert(std::same_as<std::common_type_t<Domain<First, Second, First>, Domain<Second, Third, First>>,
                           Domain<First, Second, Third>>);
static_assert(std::is_nothrow_default_constructible_v<Domain<First>>);
static_assert(std::is_nothrow_convertible_v<Third, Domain<First, Second>>);

constexpr bool test() {
  using D = Domain<First, Second>;
  static_assert(!noexcept(D::transform_sender(ex::set_value, Tagged{}, 1)));
  assert(D::transform_sender(ex::set_value, Tagged{{}, 3}, 4).value == 7);
  Sender s{3};
  static_assert(noexcept(D::transform_sender(ex::start, s, 1)));
  assert(&D::transform_sender(ex::start, s, 1) == &s);
  return true;
}

int main(int, char**) {
  assert(test());
  static_assert(test());
  return 0;
}
