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

// [exec.as.awaitable], [exec.with.awaitable.senders]

#include <cassert>
#include <concepts>
#include <coroutine>
#include <exception>
#include <execution>
#include <memory>
#include <system_error>
#include <tuple>
#include <utility>

#include "test_macros.h"

namespace ex = std::execution;

template <class T>
concept CanInherit = requires { typename ex::with_awaitable_senders<T>; };

struct Incomplete;
union Union {};
static_assert(CanInherit<Incomplete>);
static_assert(!CanInherit<const Incomplete>);
static_assert(!CanInherit<Incomplete&>);
static_assert(!CanInherit<Union>);
static_assert(!CanInherit<int>);

struct Env {
  int value;
};

struct Query : std::forwarding_query_t {
  const int& operator()(const Env& env, int n) const noexcept {
    assert(n == 7);
    return env.value;
  }
};

template <class EnvResult>
struct BasicTask {
  struct promise_type : ex::with_awaitable_senders<promise_type> {
    Env env{42};
    EnvResult get_env() const noexcept { return env; }
    BasicTask get_return_object() noexcept { return {std::coroutine_handle<promise_type>::from_promise(*this)}; }
    std::suspend_always initial_suspend() const noexcept { return {}; }
    std::suspend_always final_suspend() const noexcept { return {}; }
    void return_void() const noexcept {}
    void unhandled_exception() const noexcept { std::terminate(); }
  };

  std::coroutine_handle<promise_type> handle;
  ~BasicTask() { handle.destroy(); }
};

using Task = BasicTask<const Env&>;

template <class P>
concept AcceptsUntyped = requires(P& p) { p.set_continuation(std::coroutine_handle<>{}); };
static_assert(!AcceptsUntyped<Task::promise_type>);

struct Pending {
  void* state           = nullptr;
  void (*resume)(void*) = nullptr;
};

template <class Signature, class F>
struct Sender {
  using sender_concept = ex::sender_tag;
  F complete;
  Pending* pending = nullptr;

  template <class, class...>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<Signature>{};
  }

  template <class R>
  struct Operation {
    using operation_state_concept = ex::operation_state_tag;
    R receiver;
    F complete;
    Pending* pending;

    Operation(R r, F f, Pending* p) : receiver(std::move(r)), complete(std::move(f)), pending(p) {}
    Operation(Operation&&) = delete;

    void start() & noexcept {
      if (pending) {
        pending->state  = this;
        pending->resume = [](void* ptr) {
          auto& op = *static_cast<Operation*>(ptr);
          op.complete(std::move(op.receiver));
        };
      } else {
        complete(std::move(receiver));
      }
    }
  };

  template <class R>
  auto connect(R r) && {
    return Operation<R>{std::move(r), std::move(complete), pending};
  }
};

template <class Signature, class F>
auto send(F f, Pending* pending = nullptr) {
  return Sender<Signature, F>{std::move(f), pending};
}

struct NoStop {};
using EmptySender = Sender<ex::set_value_t(), decltype([](auto) {})>;
static_assert(!std::invocable<ex::as_awaitable_t, EmptySender, NoStop&>);
static_assert(!std::invocable<ex::as_awaitable_t, EmptySender&, Task::promise_type&>);

struct Custom {
  std::suspend_never as_awaitable(Task::promise_type&) && noexcept { return {}; }
};

struct Adapt {
  using sender_concept = ex::sender_tag;
  template <class, class...>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t(int)>{};
  }

  struct Attrs {
    auto query(ex::get_await_completion_adaptor_t) const noexcept {
      return [](Adapt&&) { return send<ex::set_value_t(int)>([](auto&& r) { ex::set_value(std::move(r), 11); }); };
    }
  };
  Attrs get_env() const noexcept { return {}; }
};

struct OwnedEnv : Env {
  static inline int live = 0;

  OwnedEnv(const Env& env) noexcept : Env(env) { ++live; }
  OwnedEnv(const OwnedEnv&) = delete;
  ~OwnedEnv() { --live; }
};

BasicTask<OwnedEnv> owned_env() {
  co_await send<ex::set_value_t()>([](auto&& r) {
    {
      const auto env = ex::get_env(r);
      assert(OwnedEnv::live == 1);
      decltype(auto) value = env.query(Query{}, 7);
      static_assert(std::same_as<decltype(value), const int&>);
      assert(OwnedEnv::live == 1);
      assert(&value == &env.query(Query{}, 7));
      assert(value == 42);
    }
    assert(OwnedEnv::live == 0);
    ex::set_value(std::move(r));
  });
}

Task values(Pending& pending, int& count) {
  co_await std::suspend_never{};
  co_await Custom{};
  int adapted = co_await Adapt{};
  assert(adapted == 11);
  co_await send<ex::set_value_t()>([&](auto&& r) {
    ++count;
    ex::set_value(std::move(r));
  });
  assert(count == 1);

  decltype(auto) single = co_await send<ex::set_value_t(const int&)>([](auto&& r) {
    static_assert(noexcept(ex::get_env(r).query(Query{}, 7)));
    const auto& env      = ex::get_env(r);
    decltype(auto) value = env.query(Query{}, 7);
    static_assert(std::same_as<decltype(value), const int&>);
    ex::set_value(std::move(r), value);
  });
  static_assert(std::same_as<decltype(single), int>);
  assert(single == 42);
  auto pair = co_await send<ex::set_value_t(int&, std::unique_ptr<int>)>(
      [ptr = std::make_unique<int>(10), &count](auto&& r) mutable {
        ex::set_value(std::move(r), count, std::move(ptr));
      },
      &pending);
  static_assert(std::same_as<decltype(pair), std::tuple<int, std::unique_ptr<int>>>);
  assert(std::get<0>(pair) == 1 && *std::get<1>(pair) == 10);
  ++count;
}

#ifndef TEST_HAS_NO_EXCEPTIONS
struct Throws {
  Throws() = default;
  Throws(const Throws&) { throw 99; }
};

Task errors() {
  try {
    co_await send<ex::set_error_t(int)>([](auto&& r) { ex::set_error(std::move(r), 5); });
    assert(false);
  } catch (int n) {
    assert(n == 5);
  }
  auto error = std::make_exception_ptr(17);
  try {
    co_await send<ex::set_error_t(std::exception_ptr)>([&](auto&& r) {
      ex::set_error(std::move(r), std::move(error));
    });
    assert(false);
  } catch (int n) {
    assert(n == 17);
  }
  auto code = std::make_error_code(std::errc::invalid_argument);
  try {
    co_await send<ex::set_error_t(std::error_code&)>([&](auto&& r) { ex::set_error(std::move(r), code); });
    assert(false);
  } catch (const std::system_error& e) {
    assert(e.code() == code);
  }
  Throws t;
  try {
    co_await send<ex::set_value_t(Throws&)>([&](auto&& r) { ex::set_value(std::move(r), t); });
    assert(false);
  } catch (int n) {
    assert(n == 99);
  }
  try {
    co_await send<ex::set_error_t(Throws&)>([&](auto&& r) { ex::set_error(std::move(r), t); });
    assert(false);
  } catch (int n) {
    assert(n == 99);
  }
}
#endif

struct Caller {
  struct promise_type {
    bool stopped = false;
    Caller get_return_object() noexcept { return {std::coroutine_handle<promise_type>::from_promise(*this)}; }
    std::suspend_always initial_suspend() const noexcept { return {}; }
    std::suspend_always final_suspend() const noexcept { return {}; }
    void return_void() const noexcept {}
    void unhandled_exception() const noexcept { std::terminate(); }
    auto unhandled_stopped() noexcept {
      stopped = true;
      return std::coroutine_handle<promise_type>::from_promise(*this);
    }
  };
  std::coroutine_handle<promise_type> handle;
  ~Caller() { handle.destroy(); }
};

Caller caller(int& count) {
  ++count;
  co_return;
}

Task stopped() {
  co_await send<ex::set_stopped_t()>([](auto&& r) { ex::set_stopped(std::move(r)); });
  assert(false);
}

int main(int, char**) {
  auto owned = owned_env();
  owned.handle.resume();
  assert(owned.handle.done());

  Pending pending;
  int count = 0;
  auto task = values(pending, count);
  task.handle.resume();
  assert(!task.handle.done() && count == 1 && pending.state);
  pending.resume(pending.state);
  assert(task.handle.done() && count == 2);

#ifndef TEST_HAS_NO_EXCEPTIONS
  auto failed = errors();
  failed.handle.resume();
  assert(failed.handle.done());
#endif

  auto parent   = caller(count);
  auto child    = stopped();
  auto& promise = child.handle.promise();
  static_assert(noexcept(promise.continuation()));
  static_assert(noexcept(promise.set_continuation(parent.handle)));
  static_assert(noexcept(promise.unhandled_stopped()));
  assert(!promise.continuation());
  promise.set_continuation(parent.handle);
  assert(promise.continuation() == parent.handle);
  child.handle.resume();
  assert(!child.handle.done());
  assert(parent.handle.done() && parent.handle.promise().stopped && count == 3);
  return 0;
}
