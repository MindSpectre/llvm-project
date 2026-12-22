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

// [exec.with.awaitable.senders], unhandled_stopped()

// RUN: %{build}
// RUN: %{run} default
// RUN: %{run} reset

#include <coroutine>
#include <cstdlib>
#include <exception>
#include <execution>
#include <string_view>

struct Promise : std::execution::with_awaitable_senders<Promise> {};

int main(int, char** argv) {
  Promise p;
  if (std::string_view(argv[1]) == "reset") {
    p.set_continuation(std::coroutine_handle<Promise>{});
    p.set_continuation(std::noop_coroutine());
  }
  std::set_terminate([] { std::_Exit(0); });
  p.unhandled_stopped();
  return 1;
}
