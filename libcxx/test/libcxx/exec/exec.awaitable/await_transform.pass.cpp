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

// [exec.awaitable]

#include <execution>

#include <cassert>
#include <concepts>
#include <coroutine>
#include <utility>

namespace ex = std::execution;

struct Promise : ex::__with_await_transform<Promise> {
  int value = 42;
};

struct Awaiter {
  int& result;

  explicit Awaiter(int& i) : result(i) {}
  Awaiter(Awaiter&&) = delete;

  bool await_ready() & { return true; }
  void await_suspend(std::coroutine_handle<Promise>) & {}
  int& await_resume() & { return result; }
};

struct Adapted {
  Awaiter as_awaitable(Promise& p) && noexcept { return Awaiter(p.value); }
  Awaiter& as_awaitable(Promise&) & { return member; }

  Awaiter member;
};

int main(int, char**) {
  Promise p;
  int i = 0;
  Adapted a{Awaiter(i)};

  static_assert(noexcept(p.await_transform(std::move(a))));
  static_assert(std::same_as<decltype(p.await_transform(std::move(a))), Awaiter>);
  auto by_value = p.await_transform(std::move(a));
  assert(&by_value.await_resume() == &p.value);

  static_assert(!noexcept(p.await_transform(a)));
  static_assert(std::same_as<decltype(p.await_transform(a)), Awaiter&>);
  assert(&p.await_transform(a) == &a.member);

  static_assert(noexcept(p.await_transform(a.member)));
  static_assert(std::same_as<decltype(p.await_transform(std::move(a.member))), Awaiter&&>);
  assert(&p.await_transform(a.member) == &a.member);

  return 0;
}
