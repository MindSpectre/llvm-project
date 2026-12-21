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

// [exec.opstate.start]

#include <execution>

struct Throwing {
  void start();
};

struct NonVoid {
  int start() noexcept;
};

void test(Throwing& throwing, NonVoid& non_void) {
  std::execution::start(throwing); // expected-error@*:* {{start must be noexcept}}
  std::execution::start(non_void); // expected-error@*:* {{start must return void}}
}
