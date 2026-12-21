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

// [exec.fwd.env], [exec.get.allocator], [exec.get.scheduler.allocator], [exec.get.stop.token]

#include <cassert>
#include <concepts>
#include <execution>
#include <functional>
#include <memory>
#include <stop_token>
#include <type_traits>
#include <utility>

#include "test_macros.h"

namespace ex = std::execution;

struct ByInheritance : std::forwarding_query_t {};
struct Private : private std::forwarding_query_t {};

struct ByMember {
  constexpr bool query(std::forwarding_query_t) const noexcept { return true; }
};

struct Override : std::forwarding_query_t {
  constexpr bool query(std::forwarding_query_t) const noexcept { return false; }
};

static_assert(!std::forwarding_query(0));
static_assert(!std::forwarding_query(Private{}));
static_assert(std::forwarding_query(ByInheritance{}));
static_assert(std::forwarding_query(ByMember{}));
static_assert(!std::forwarding_query(Override{}));
static_assert(noexcept(std::forwarding_query(Override{})));
static_assert(std::forwarding_query(std::get_allocator));
static_assert(std::forwarding_query(std::get_scheduler_allocator));

using Alloc          = std::allocator<int>;
using SchedulerAlloc = std::allocator<long>;

struct MutableOnly {
  Alloc query(std::get_allocator_t) noexcept;
  Alloc query(std::get_scheduler_allocator_t) noexcept;
#ifndef TEST_HAS_NO_THREADS
  std::stop_token query(std::get_stop_token_t) noexcept;
#endif
};

struct ConstLookup {
  void query(std::get_allocator_t) = delete;
  constexpr Alloc query(std::get_allocator_t) const noexcept { return {}; }
  SchedulerAlloc query(std::get_scheduler_allocator_t) noexcept;
};

static_assert(!std::invocable<std::get_allocator_t, ex::env<>>);
static_assert(!std::invocable<std::get_scheduler_allocator_t, ex::env<>>);
static_assert(!std::invocable<std::get_allocator_t, MutableOnly&>);
static_assert(!std::invocable<std::get_scheduler_allocator_t, MutableOnly&>);
static_assert(std::same_as<std::invoke_result_t<std::get_allocator_t, ConstLookup&>, Alloc>);
static_assert(std::same_as<std::invoke_result_t<std::get_scheduler_allocator_t, ConstLookup>, Alloc>);

constexpr bool test() {
  Alloc alloc;
  SchedulerAlloc scheduler_alloc;
  auto fallback = ex::env{ex::prop{std::get_allocator, std::cref(alloc)}};
  static_assert(noexcept(std::get_allocator(fallback)));
  static_assert(noexcept(std::get_scheduler_allocator(fallback)));
  static_assert(std::same_as<decltype(std::get_allocator(fallback)), const Alloc&>);
  assert(&std::get_allocator(fallback) == &alloc);
  assert(&std::get_scheduler_allocator(std::move(fallback)) == &alloc);

  auto override = ex::env{fallback, ex::prop{std::get_scheduler_allocator, std::ref(scheduler_alloc)}};
  static_assert(noexcept(std::get_scheduler_allocator(override)));
  static_assert(std::same_as<decltype(std::get_scheduler_allocator(override)), SchedulerAlloc&>);
  assert(&std::get_allocator(override) == &alloc);
  assert(&std::get_scheduler_allocator(override) == &scheduler_alloc);

#ifndef TEST_HAS_NO_THREADS
  static_assert(std::forwarding_query(std::get_stop_token));
  static_assert(std::same_as<std::stop_token_of_t<ex::env<>>, std::never_stop_token>);
  static_assert(std::same_as<std::stop_token_of_t<MutableOnly&>, std::never_stop_token>);
  static_assert(noexcept(std::get_stop_token(fallback)));
  assert(!std::get_stop_token(fallback).stop_possible());
#endif
  return true;
}

int main(int, char**) {
  assert(test());
  static_assert(test());
#ifndef TEST_HAS_NO_THREADS
  std::inplace_stop_source source;
  auto token = source.get_token();
  auto e =
      ex::env{ex::prop{std::get_stop_token, std::cref(token)}, ex::prop{std::get_stop_token, std::never_stop_token{}}};
  static_assert(noexcept(std::get_stop_token(e)));
  static_assert(std::same_as<decltype(std::get_stop_token(e)), const std::inplace_stop_token&>);
  static_assert(std::same_as<std::stop_token_of_t<decltype(e)&>, std::inplace_stop_token>);
  assert(&std::get_stop_token(e) == &token);
  source.request_stop();
  assert(std::get_stop_token(e).stop_requested());
#endif
  return 0;
}
