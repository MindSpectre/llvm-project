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

int main(int, char**) {
  test(false);
  test(true);
  return 0;
}
