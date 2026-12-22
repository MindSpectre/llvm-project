//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads
// REQUIRES: std-at-least-c++26

// [exec.sync.wait] this_thread::sync_wait

#include <cassert>
#include <exception>
#include <execution>
#include <initializer_list>
#include <memory>
#include <optional>
#include <system_error>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>

#include "make_test_thread.h"
#include "test_macros.h"

namespace ex = std::execution;
using std::this_thread::sync_wait;
using std::this_thread::sync_wait_t;

static_assert(std::is_same_v<decltype(sync_wait), const sync_wait_t>);

enum class Channel { value, error, stopped };

template <class T>
struct Sender {
  using sender_concept = ex::sender_tag;
  Channel channel;
  T data;

  template <class, class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t(const T&), ex::set_error_t(const T&), ex::set_stopped_t()>{};
  }

  template <class R>
  struct Operation {
    using operation_state_concept = ex::operation_state_tag;
    R rcvr;
    Channel channel;
    T data;

    void start() & noexcept {
      switch (channel) {
      case Channel::value:
        return ex::set_value(std::move(rcvr), std::as_const(data));
      case Channel::error:
        return ex::set_error(std::move(rcvr), std::as_const(data));
      case Channel::stopped:
        return ex::set_stopped(std::move(rcvr));
      }
    }
  };

  template <class R>
  auto connect(R rcvr) && {
    return Operation<R>{std::move(rcvr), channel, std::move(data)};
  }
};

struct Custom;

struct Domain {
  static std::optional<std::tuple<int>> apply_sender(sync_wait_t, Custom&) { return std::tuple(1); }
  static std::optional<std::tuple<int>> apply_sender(sync_wait_t, Custom&&) { return std::tuple(2); }
};

struct Custom {
  using sender_concept = ex::sender_tag;

  template <class, class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t(int)>{};
  }

  struct Attrs {
    template <class Env>
      requires requires(const Env& env) { ex::get_delegation_scheduler(env); }
    Domain query(ex::get_completion_domain_t<ex::set_value_t>, const Env&) const noexcept;
  };

  // Only the type of the completion domain is used.
  Attrs get_env() const noexcept;
};

template <class S>
concept CanApply = requires(S&& s) { sync_wait.apply_sender(std::forward<S>(s)); };
static_assert(!CanApply<Custom>);
static_assert(CanApply<Sender<int>>);

#ifndef TEST_HAS_NO_EXCEPTIONS
struct ThrowOnCopy {
  ThrowOnCopy()              = default;
  ThrowOnCopy(ThrowOnCopy&&) = default;
  ThrowOnCopy(const ThrowOnCopy&) { throw 42; }
};

void test_errors() {
  for (auto channel : {Channel::value, Channel::error}) {
    try {
      (void)sync_wait(Sender{channel, ThrowOnCopy{}});
      assert(false);
    } catch (int i) {
      assert(i == 42);
    }
  }

  try {
    (void)sync_wait(Sender{Channel::error, 23});
    assert(false);
  } catch (int i) {
    assert(i == 23);
  }

  auto ptr = std::make_exception_ptr(99);
  try {
    (void)sync_wait(Sender{Channel::error, ptr});
    assert(false);
  } catch (int i) {
    assert(i == 99);
  }

  auto ec = std::make_error_code(std::errc::operation_canceled);
  try {
    (void)sync_wait(Sender{Channel::error, ec});
    assert(false);
  } catch (const std::system_error& e) {
    assert(e.code() == ec);
  }
}
#endif

void test_schedulers() {
  ex::run_loop loop;
  auto worker    = support::make_test_thread([&] { loop.run(); });
  auto thread_id = []() noexcept { return std::this_thread::get_id(); };
  auto result    = sync_wait(ex::schedule(loop.get_scheduler()) | ex::then(thread_id));
  assert(result == std::tuple(worker.get_id()));

  auto delegate   = ex::read_env([](const auto& env) noexcept -> decltype(ex::get_delegation_scheduler(env)) {
    auto scheduler = ex::get_delegation_scheduler(env);
    assert(scheduler == ex::get_scheduler(env));
    assert(scheduler == ex::get_start_scheduler(env));
    return scheduler;
  });
  auto round_trip = ex::let_value([&](auto& home) {
    return ex::schedule(loop.get_scheduler()) | ex::continues_on(home) | ex::then(thread_id);
  });
  auto back       = sync_wait(std::move(delegate) | std::move(round_trip));
  assert(back == std::tuple(std::this_thread::get_id()));
  loop.finish();
  worker.join();
}

int main(int, char**) {
  auto empty = sync_wait(ex::just());
  static_assert(std::is_same_v<decltype(empty), std::optional<std::tuple<>>>);
  assert(empty.has_value());

  auto values = sync_wait(ex::just(7, std::make_unique<int>(11)));
  static_assert(std::is_same_v<decltype(values), std::optional<std::tuple<int, std::unique_ptr<int>>>>);
  assert(values && std::get<0>(*values) == 7 && *std::get<1>(*values) == 11);

  auto ref = sync_wait(Sender{Channel::value, 17});
  static_assert(std::is_same_v<decltype(ref), std::optional<std::tuple<int>>>);
  assert(ref == std::tuple(17));
  assert(!sync_wait(Sender{Channel::stopped, 0}));

  Custom custom;
  assert(sync_wait(custom) == std::tuple(1));
  assert(sync_wait(Custom{}) == std::tuple(2));

#ifndef TEST_HAS_NO_EXCEPTIONS
  test_errors();
#endif
  test_schedulers();
  return 0;
}
