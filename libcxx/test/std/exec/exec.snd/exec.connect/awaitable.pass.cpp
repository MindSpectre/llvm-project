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

// [exec.connect]

#include <cassert>
#include <concepts>
#include <coroutine>
#include <exception>
#include <execution>
#include <utility>

#include "test_macros.h"

namespace ex = std::execution;

struct Immediate {
  bool await_ready() noexcept { return true; }
  void await_suspend(std::coroutine_handle<>) noexcept { assert(false); }
  int await_resume() noexcept { return 42; }
};

struct Empty : Immediate {
  void await_resume() noexcept {}
};

struct Stopped : Immediate {
  bool await_ready() noexcept { return false; }
  template <class Promise>
  std::coroutine_handle<> await_suspend(std::coroutine_handle<Promise> h) noexcept {
    return h.promise().unhandled_stopped();
  }
};

struct Delayed : Immediate {
  std::coroutine_handle<>* pending;
  bool await_ready() noexcept { return false; }
  void await_suspend(std::coroutine_handle<> h) noexcept { *pending = h; }
};

#ifndef TEST_HAS_NO_EXCEPTIONS
struct Failed : Immediate {
  int await_resume() { throw -1; }
};
#endif

struct Result {
  int value              = 0;
  void* operation        = nullptr;
  void (*destroy)(void*) = nullptr;
};

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  Result* result;

  void finish(int n) noexcept {
    assert(result->value == 0);
    result->value = n;
    // Completion can immediately destroy the suspended coroutine and the receiver.
    result->destroy(std::exchange(result->operation, nullptr));
  }
  void set_value(int&& n) && noexcept { finish(n); }
  void set_value() && noexcept { finish(1); }
  void set_stopped() && noexcept { finish(-2); }
  void set_error(std::exception_ptr ep) && noexcept {
#ifndef TEST_HAS_NO_EXCEPTIONS
    try {
      std::rethrow_exception(ep);
    } catch (int n) {
      finish(n);
    }
#else
    (void)ep;
    assert(false);
#endif
  }
};

struct Incomplete : Receiver {
  void set_stopped() && = delete;
};

static_assert(!std::invocable<ex::connect_t, Immediate, Incomplete>);
static_assert(!noexcept(ex::connect(Immediate{}, Receiver{})));

template <class Awaitable>
void check(Awaitable a, int expected, std::coroutine_handle<>* pending = nullptr) {
  using Operation = ex::connect_result_t<Awaitable, Receiver>;
  static_assert(ex::operation_state<Operation>);
  static_assert(!std::move_constructible<Operation>);

  Result result;
  result.destroy   = [](void* op) { delete static_cast<Operation*>(op); };
  auto* op         = new Operation(ex::connect(std::move(a), Receiver{&result}));
  result.operation = op;
  assert(result.value == 0);
  ex::start(*op);
  if (pending) {
    assert(*pending && result.value == 0);
    std::exchange(*pending, {}).resume();
  }
  assert(result.value == expected && result.operation == nullptr);
}

struct Env {
  int* value;
};

struct Reference : Immediate {
  int* value;
  int& await_resume() noexcept { return *value; }
};

struct Adaptable {
  int* calls;

  // Only the actual coroutine promise supplies this environment. Checking
  // the signature with an empty environment must not instantiate this body.
  template <class Promise>
  Reference as_awaitable(Promise& p) && noexcept {
    ++*calls;
    return {{}, p.get_env().value};
  }
};

struct RefReceiver {
  using receiver_concept = ex::receiver_tag;
  Env env;

  explicit RefReceiver(int& value) noexcept : env{&value} {}
  RefReceiver(RefReceiver&& other) noexcept : env(std::exchange(other.env, {})) {}

  const Env& get_env() const noexcept {
    // Transform the sender before moving the receiver into the coroutine.
    assert(env.value);
    return env;
  }
  void set_value(int& n) && noexcept {
    assert(&n == env.value);
    ++n;
  }
  void set_error(std::exception_ptr) && noexcept { assert(false); }
  void set_stopped() && noexcept { assert(false); }
};

static_assert(ex::sender<Adaptable>);
static_assert(ex::dependent_sender<Adaptable>);
static_assert(
    std::same_as<
        ex::completion_signatures_of_t<Adaptable, const Env&>,
        ex::completion_signatures<ex::set_value_t(int&), ex::set_error_t(std::exception_ptr), ex::set_stopped_t()>>);

int main(int, char**) {
  check(Immediate{}, 42);
  check(Empty{}, 1);
  check(Stopped{}, -2);
  std::coroutine_handle<> pending;
  check(Delayed{{}, &pending}, 42, &pending);
#ifndef TEST_HAS_NO_EXCEPTIONS
  check(Failed{}, -1);
#endif

  int calls = 0;
  int value = 23;
  auto op   = ex::connect(Adaptable{&calls}, RefReceiver{value});
  assert(calls == 0 && value == 23);
  ex::start(op);
  assert(calls == 1 && value == 24);
  return 0;
}
