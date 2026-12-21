//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads
// REQUIRES: std-at-least-c++26

// [exec.when.all] Propagate stop requests to every child and wait for all arrivals.

#include <cassert>
#include <execution>
#include <optional>
#include <stop_token>
#include <type_traits>
#include <utility>

namespace ex = std::execution;

struct WaitForStop {
  using sender_concept = ex::sender_tag;
  int& calls;

  template <class, class Env>
  static consteval auto get_completion_signatures() {
    static_assert(std::is_same_v<std::stop_token_of_t<Env>, std::inplace_stop_token>);
    return ex::completion_signatures<ex::set_stopped_t()>{};
  }

  template <class R>
  struct Operation {
    using operation_state_concept = ex::operation_state_tag;

    struct Notify {
      Operation& op;
      void operator()() const noexcept {
        ++op.calls;
        ex::set_stopped(std::move(op.rcvr));
      }
    };

    R rcvr;
    int& calls;
    std::optional<std::inplace_stop_callback<Notify>> callback;

    void start() & noexcept {
      auto token = std::get_stop_token(ex::get_env(rcvr));
      assert(!token.stop_requested());
      callback.emplace(token, Notify{*this});
    }
  };

  template <class R>
  auto connect(R rcvr) const noexcept {
    return Operation<R>{std::move(rcvr), calls, {}};
  }
};

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  std::stop_token token;
  auto get_env() const noexcept { return ex::prop{std::get_stop_token, token}; }
  void set_error(int&& n) && noexcept { result += n; }
  void set_stopped() && noexcept { result -= 1; }
  void set_value(std::inplace_stop_token&& t) && noexcept { result += t.stop_requested() ? 42 : 0; }
};

void test_sibling_stop() {
  int calls  = 0;
  int result = 0;
  auto op = ex::connect(ex::when_all(WaitForStop{calls}, ex::just_error(9), ex::just_error(10)), Receiver{result, {}});
  ex::start(op);
  assert(calls == 1 && result == 9);
}

void test_error_after_stop() {
  int calls  = 0;
  int result = 0;
  auto op = ex::connect(ex::when_all(WaitForStop{calls}, ex::just_stopped(), ex::just_error(7)), Receiver{result, {}});
  ex::start(op);
  assert(calls == 1 && result == 7);
}

void test_stop_before_start() {
  std::stop_source source;
  int result = 0;
  auto op    = ex::connect(ex::when_all(ex::read_env(std::get_stop_token)), Receiver{result, source.get_token()});
  source.request_stop();
  ex::start(op);
  assert(result == 42);
}

struct Destroy {
  using receiver_concept = ex::receiver_tag;
  std::inplace_stop_token token;
  int& calls;
  void*& operation;
  void (*destroy)(void*);
  auto get_env() const noexcept { return ex::prop{std::get_stop_token, token}; }
  void set_stopped() && noexcept {
    assert(calls == 2);
    destroy(std::exchange(operation, nullptr));
  }
};

void test_external_stop() {
  std::inplace_stop_source source;
  int calls       = 0;
  void* operation = nullptr;
  auto sender     = ex::when_all(WaitForStop{calls}, WaitForStop{calls});
  using Operation = ex::connect_result_t<decltype(sender), Destroy>;
  Destroy rcvr{source.get_token(), calls, operation, [](void* p) { delete static_cast<Operation*>(p); }};
  operation = new Operation(ex::connect(std::move(sender), rcvr));
  ex::start(*static_cast<Operation*>(operation));
  assert(calls == 0);
  source.request_stop();
  assert(calls == 2 && operation == nullptr);
}

int main(int, char**) {
  test_sibling_stop();
  test_error_after_stop();
  test_stop_before_start();
  test_external_stop();
  return 0;
}
