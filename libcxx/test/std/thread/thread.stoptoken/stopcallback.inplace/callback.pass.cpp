//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// UNSUPPORTED: no-threads, libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [stopcallback.inplace]

#include <atomic>
#include <cassert>
#include <chrono>
#include <concepts>
#include <memory>
#include <stop_token>
#include <thread>
#include <type_traits>

#include "make_test_thread.h"

using Token = std::inplace_stop_token;

struct Callback {
  explicit Callback(int&) noexcept;
  explicit Callback(const int&);
  void operator()() &&;
};

using Registration = std::inplace_stop_callback<Callback>;
static_assert(std::same_as<Registration, std::stop_callback_for_t<Token, Callback>>);
static_assert(std::same_as<Registration::callback_type, Callback>);
static_assert(std::is_nothrow_constructible_v<Registration, Token, int&>);
static_assert(std::is_constructible_v<Registration, Token, const int&>);
static_assert(!std::is_nothrow_constructible_v<Registration, Token, const int&>);
static_assert(!std::is_constructible_v<Registration, Token, Token>);
static_assert(!std::is_copy_constructible_v<Registration>);
static_assert(!std::is_move_constructible_v<Registration>);
static_assert(!std::is_copy_assignable_v<Registration>);
static_assert(!std::is_move_assignable_v<Registration>);

struct Immovable {
  int& calls;
  explicit Immovable(int& count) : calls(count) {}
  Immovable(Immovable&&) = delete;
  void operator()() && { ++calls; }
};

struct Factory {
  int& calls;
  operator Immovable() && { return Immovable(calls); }
};

static_assert(std::constructible_from<Immovable, Factory>);

struct DeleteSelf {
  std::unique_ptr<std::inplace_stop_callback<DeleteSelf>>& self;
  void operator()() && { self.reset(); }
};

struct State {
  std::atomic<bool> started       = false;
  std::atomic<bool> unregistering = false;
  std::atomic<bool> finished      = false;
};

struct BlockingCallback {
  State& state;

  void operator()() && {
    state.started = true;
    state.started.notify_one();
    state.unregistering.wait(false);
    // Give the other thread time to enter the registration's destructor.
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    state.finished.store(true, std::memory_order_relaxed);
  }

  ~BlockingCallback() { assert(state.finished.load(std::memory_order_relaxed)); }
};

int main(int, char**) {
  {
    std::inplace_stop_source source;
    int calls = 0;
    auto fn   = [&] { ++calls; };
    std::inplace_stop_callback disengaged(Token{}, [] { assert(false); });
    std::inplace_stop_callback active(source.get_token(), fn);
    static_assert(std::same_as<decltype(active), std::inplace_stop_callback<decltype(fn)>>);
    {
      std::inplace_stop_callback removed(source.get_token(), [] { assert(false); });
    }
    assert(calls == 0);
    assert(source.request_stop());
    assert(calls == 1);
    assert(!source.request_stop());
    assert(calls == 1);
  }

  // A conversion can initialize the callback without moving it.
  {
    std::inplace_stop_source source;
    int calls = 0;
    std::inplace_stop_callback<Immovable> callback(source.get_token(), Factory{calls});
    assert(source.request_stop());
    assert(calls == 1);
  }

  // A late registration is invoked synchronously on the registering thread.
  {
    std::inplace_stop_source source;
    auto requester = support::make_test_thread([&] { assert(source.request_stop()); });
    requester.join();
    int calls   = 0;
    auto thread = std::this_thread::get_id();
    auto fn     = [&] {
      assert(thread == std::this_thread::get_id());
      ++calls;
    };
    {
      std::inplace_stop_callback<decltype(fn)&> callback(source.get_token(), fn);
      assert(calls == 1);
    }
    assert(calls == 1);
  }

  // A callback can destroy its own registration without blocking.
  {
    std::inplace_stop_source source;
    std::unique_ptr<std::inplace_stop_callback<DeleteSelf>> callback;
    callback = std::make_unique<std::inplace_stop_callback<DeleteSelf>>(source.get_token(), DeleteSelf{callback});
    assert(source.request_stop());
    assert(!callback);
  }

  // Deregistration on a different thread must wait before destroying the callable.
  {
    std::inplace_stop_source source;
    State state;
    auto callback  = std::make_unique<std::inplace_stop_callback<BlockingCallback>>(source.get_token(), state);
    auto requester = support::make_test_thread([&] { assert(source.request_stop()); });
    state.started.wait(false);
    state.unregistering = true;
    state.unregistering.notify_one();
    callback.reset();
    requester.join();
  }

  return 0;
}
