//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.snd.expos] product-type, allocator-aware-forward and emplace-from.

#include <cassert>
#include <execution>
#include <memory>
#include <type_traits>
#include <utility>

namespace ex = std::execution;

struct Immovable {
  constexpr explicit Immovable(int n) : value(n) {}
  Immovable(Immovable&&) = delete;
  int value;
};

struct Data {
  using allocator_type        = std::allocator<int>;
  constexpr Data()            = default;
  constexpr Data(const Data&) = default;
  constexpr Data(const Data&, allocator_type) : initialized(1) {}
  constexpr Data(Data&&, allocator_type) : initialized(2) {}
  int initialized = 0;
};

struct Context {
  constexpr auto get_env() const noexcept { return ex::prop{std::get_allocator, std::allocator<int>{}}; }
};

template <class T>
concept CanApply = requires(T t) { t.__apply([](int) {}); };

constexpr bool test() {
  using Product = ex::__product_type<int, int>;
  static_assert(std::is_aggregate_v<Product>);
  static_assert(!CanApply<Product>);
  static_assert(std::is_same_v<decltype(std::declval<Product&>().get<0>()), int&>);
  static_assert(std::is_same_v<decltype(std::declval<Product&&>().get<0>()), int&&>);
  static_assert(std::is_same_v<decltype(std::declval<const Product&>().get<0>()), const int&>);
  static_assert(std::is_same_v<decltype(std::declval<const Product&&>().get<0>()), const int&&>);

  ex::__product_type<Immovable, Immovable> p{{{Immovable(42)}, {Immovable(24)}}};
  auto& [a, b] = p;
  assert(&a == &p.get<0>() && &b == &p.get<1>());
  auto sum = [](Immovable&& x, Immovable&& y) noexcept { return x.value + y.value; };
  static_assert(noexcept(std::move(p).__apply(sum)));
  assert(std::move(p).__apply(sum) == 66);
  static_assert(!noexcept(ex::__product_type<>{}.__apply([] {})));

  auto make = ex::__emplace_from{[]() noexcept { return Immovable(3); }};
  static_assert(noexcept(std::move(make)()));
  Immovable i = std::move(make);
  assert(i.value == 3);

  Data data;
  static_assert(std::is_same_v<decltype(ex::__allocator_aware_forward(data, 0)), Data&>);
  static_assert(std::is_same_v<decltype(ex::__allocator_aware_forward(Data{}, 0)), Data&&>);
  assert(ex::__allocator_aware_forward(data, Context{}).initialized == 1);
  ex::__product_type<Data, int, Data> elements{{{Data{}}, {3}, {Data{}}}};
  auto copied = ex::__allocator_aware_forward(elements, Context{});
  auto moved  = ex::__allocator_aware_forward(std::move(elements), Context{});
  int x       = 1;
  ex::__product_type<int&> reference{{{x}}};
  auto alias = ex::__allocator_aware_forward(reference, Context{});
  assert(&alias.get<0>() == &x);
  auto moved_alias = ex::__allocator_aware_forward(std::move(reference), Context{});
  static_assert(std::is_same_v<decltype(std::move(moved_alias).get<0>()), int&>);
  assert(&std::move(moved_alias).get<0>() == &x);

  ex::__product_type<int&&> rvalue{{{std::move(x)}}};
  static_assert(std::is_same_v<decltype(rvalue.get<0>()), int&>);
  static_assert(std::is_same_v<decltype(std::move(rvalue).get<0>()), int&&>);
  auto address = [](int&& v) noexcept { return &v; };
  assert(std::move(rvalue).__apply(address) == &x);
  auto forwarded = ex::__allocator_aware_forward(std::move(rvalue), Context{});
  assert(std::move(forwarded).__apply(address) == &x);
  assert(copied.get<0>().initialized == 1 && copied.get<1>() == 3 && copied.get<2>().initialized == 1);
  assert(moved.get<0>().initialized == 2 && moved.get<1>() == 3 && moved.get<2>().initialized == 2);
  return true;
}

int main(int, char**) {
  static_assert(test());
  test();
  return 0;
}
