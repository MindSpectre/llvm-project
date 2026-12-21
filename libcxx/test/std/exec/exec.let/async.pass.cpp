//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads
// REQUIRES: std-at-least-c++26

// [exec.let] Keep the arguments and function alive until the next operation completes.

#include <cassert>
#include <execution>
#include <memory>
#include <stop_token>
#include <type_traits>
#include <utility>

namespace ex = std::execution;

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  ex::run_loop& loop;
  int& result;
  std::inplace_stop_token token;

  auto get_env() const noexcept { return ex::prop{std::get_stop_token, token}; }
  void set_value(int n) && noexcept {
    result = n;
    loop.finish();
  }
  void set_stopped() && noexcept {
    result = -1;
    loop.finish();
  }
};

struct Deferred {
  ex::run_loop& loop;
  std::unique_ptr<int> increment;

  auto operator()(std::unique_ptr<int>& n) && noexcept {
    return ex::schedule(loop.get_scheduler()) | ex::then([this, &n]() noexcept { return *n + *increment; });
  }
};

void test(bool stop) {
  ex::run_loop loop;
  std::inplace_stop_source source;
  int result  = 0;
  auto sender = ex::just(std::make_unique<int>(40)) | ex::let_value(Deferred{loop, std::make_unique<int>(2)});
  auto op     = ex::connect(std::move(sender), Receiver{loop, result, source.get_token()});
  ex::start(op);
  assert(result == 0);
  if (stop)
    source.request_stop();
  loop.run();
  assert(result == (stop ? -1 : 42));
}

void test_inline() {
  ex::run_loop loop;
  auto scheduler = loop.get_scheduler();
  auto sender =
      ex::schedule(scheduler) | ex::let_value([]() noexcept { return ex::just() | ex::then([]() noexcept {}); });
  assert(ex::get_completion_scheduler<ex::set_value_t>(ex::get_env(sender), ex::env<>{}) == scheduler);

  // The next continuation must see the scheduler of the first operation.
  auto next  = sender | ex::let_value([scheduler]() noexcept {
                return ex::read_env(ex::get_start_scheduler) |
                       ex::then([scheduler](auto sch) noexcept { return sch == scheduler ? 42 : 0; });
               });
  int result = 0;
  auto op    = ex::connect(next, Receiver{loop, result, {}});
  ex::start(op);
  loop.run();
  assert(result == 42);

  auto mapped = ex::schedule(scheduler) | ex::let_value([]() noexcept {
                  return ex::just_error(1) | ex::upon_error([](int) noexcept { return 2; }) | ex::then([](int) {});
                });
  auto attrs  = ex::get_env(mapped);
  assert(ex::get_completion_scheduler<ex::set_value_t>(attrs, ex::env<>{}) == scheduler);
  assert(ex::get_completion_scheduler<ex::set_error_t>(attrs, ex::env<>{}) == scheduler);

  auto nested =
      ex::schedule(scheduler) | ex::let_value([]() noexcept {
        return ex::just() | ex::let_value([]() noexcept { return ex::read_env([](const auto&) { return 0; }); });
      });
  assert(ex::get_completion_scheduler<ex::set_error_t>(ex::get_env(nested), ex::env<>{}) == scheduler);

  ex::run_loop other;
  auto external =
      ex::schedule(scheduler) |
      ex::let_value([&]() noexcept { return ex::schedule(other.get_scheduler()) | ex::then([]() noexcept {}); });
  static_assert(
      !std::
          is_invocable_v<ex::get_completion_scheduler_t<ex::set_value_t>, ex::env_of_t<decltype(external)>, ex::env<>>);
}

int main(int, char**) {
  test_inline();
  test(false);
  test(true);
  return 0;
}
