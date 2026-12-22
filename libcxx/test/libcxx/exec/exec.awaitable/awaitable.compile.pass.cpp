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

#include <concepts>
#include <coroutine>

namespace ex = std::execution;

struct Ready {
  explicit operator bool() const;
};

template <class Result, class Suspend = void, class Promise = void>
struct Awaiter {
  Ready await_ready() &;
  Suspend await_suspend(std::coroutine_handle<Promise>) &;
  Result await_resume() &;
};

static_assert(ex::__is_awaitable<Awaiter<void>>);
static_assert(std::same_as<ex::__await_result_t<Awaiter<void>>, void>);
static_assert(ex::__is_awaitable<Awaiter<int, bool>>);
static_assert(ex::__is_awaitable<Awaiter<int, std::coroutine_handle<>>>);
static_assert(!ex::__is_awaitable<const Awaiter<int>&>);
static_assert(!ex::__is_awaitable<int>);
static_assert(!ex::__is_awaitable<void>);

using BadSuspend = Awaiter<int, int>;
static_assert(!ex::__is_awaitable<BadSuspend>);
static_assert(!ex::__is_awaitable<Awaiter<int, bool&>>);
static_assert(!ex::__is_awaitable<Awaiter<int, std::coroutine_handle<>&>>);

struct BadReady : Awaiter<int> {
  void await_ready();
};
struct BadResume : Awaiter<int> {
  int await_resume() &&;
};
static_assert(!ex::__is_awaitable<BadReady>);
static_assert(!ex::__is_awaitable<BadResume>);

struct Member {
  Awaiter<long&> operator co_await() &;
  Awaiter<const int&&> operator co_await() &&;
};
static_assert(std::same_as<ex::__await_result_t<Member&>, long&>);
static_assert(std::same_as<ex::__await_result_t<Member>, const int&&>);
static_assert(!ex::__is_awaitable<const Member&>);

struct MemberWithFallback {
  Awaiter<int&> operator co_await() const;

  template <class T>
  friend auto operator co_await(const T&) {
    static_assert(false, "the losing non-member overload must not be instantiated");
  }
};
static_assert(ex::sender<MemberWithFallback>);
static_assert(std::same_as<ex::__await_result_t<MemberWithFallback>, int&>);

namespace adl {
struct Free {
  Free(Free&&) = delete;
  friend Awaiter<const short&>& operator co_await(Free);
};
} // namespace adl

// A prvalue operand needs no move to a by-value parameter.
static_assert(std::same_as<ex::__await_result_t<adl::Free>, const short&>);
static_assert(!ex::__is_awaitable<adl::Free&&>);

struct Promise {
  Member& await_transform(int) &;
};
static_assert(ex::__is_awaitable<int, Promise>);
static_assert(std::same_as<ex::__await_result_t<int, Promise>, long&>);
static_assert(!ex::__is_awaitable<Awaiter<int>, Promise>);

struct PlainPromise {};
using Typed = Awaiter<int, std::coroutine_handle<PlainPromise>, PlainPromise>;
static_assert(ex::__is_awaitable<Typed, PlainPromise>);
static_assert(!ex::__is_awaitable<Typed>);

struct Env {};
using EnvPromise = ex::__env_promise<Env>;
static_assert(std::same_as<ex::env_of_t<EnvPromise>, const Env&>);
static_assert(requires(EnvPromise& p) {
  { p.unhandled_stopped() } noexcept -> std::same_as<std::coroutine_handle<>>;
});

struct Adapted {
  Awaiter<int&, bool, EnvPromise> as_awaitable(EnvPromise&) &&;
};
static_assert(!ex::__is_awaitable<Adapted>);
static_assert(!ex::__is_awaitable<Adapted&, EnvPromise>);
static_assert(std::same_as<ex::__await_result_t<Adapted, EnvPromise>, int&>);

struct InvalidAdapter : Awaiter<short> {
  BadSuspend as_awaitable(EnvPromise&);
};
static_assert(std::same_as<ex::__await_result_t<InvalidAdapter, EnvPromise>, short>);

// The coroutine must be able to materialize a prvalue awaiter.
struct Undestructible : Awaiter<int> {
  ~Undestructible() = delete;
};
struct BadMember {
  Undestructible operator co_await();
};
struct BadAdapter {
  Undestructible as_awaitable(EnvPromise&);
};
static_assert(!ex::__is_awaitable<Undestructible>);
static_assert(ex::__is_awaitable<Undestructible&>);
static_assert(!ex::__is_awaitable<BadMember>);
static_assert(!ex::__is_awaitable<BadAdapter, EnvPromise>);

struct WithSenders : ex::with_awaitable_senders<WithSenders> {};
struct Self : Awaiter<int, void, WithSenders> {
  Self as_awaitable(WithSenders&);
};

// Probing the promise's transformation must not recursively evaluate the
// is-awaitable mandate for the same type.
static_assert(ex::__is_awaitable<Self, WithSenders>);
static_assert(std::same_as<ex::__await_result_t<Self, WithSenders>, int>);
