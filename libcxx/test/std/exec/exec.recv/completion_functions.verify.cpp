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

// [exec.set.value], [exec.set.error], [exec.set.stopped]

#include <execution>

namespace ex = std::execution;

struct Throwing {
  void set_value();
  void set_error(int);
  void set_stopped();
};

struct NonVoid {
  int set_value() noexcept;
  int set_error(int) noexcept;
  int set_stopped() noexcept;
};

// Unevaluated calls still have to satisfy the mandates.
using Value   = decltype(ex::set_value(Throwing{}));    // expected-error@*:* {{set_value must be noexcept}}
using Error   = decltype(ex::set_error(Throwing{}, 0)); // expected-error@*:* {{set_error must be noexcept}}
using Stopped = decltype(ex::set_stopped(Throwing{}));  // expected-error@*:* {{set_stopped must be noexcept}}

void test() {
  ex::set_value(NonVoid{});    // expected-error@*:* {{set_value must return void}}
  ex::set_error(NonVoid{}, 0); // expected-error@*:* {{set_error must return void}}
  ex::set_stopped(NonVoid{});  // expected-error@*:* {{set_stopped must return void}}
}
