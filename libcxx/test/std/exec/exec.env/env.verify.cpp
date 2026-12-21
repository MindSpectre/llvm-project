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

// [exec.prop], [exec.get.env]

#include <execution>

namespace ex = std::execution;

struct Throwing {
  ex::env<> get_env() const;
};

struct NonQueryable {
  void get_env() const noexcept;
};

struct NotCallable {
  int operator()(int) const;
};

using ThrowingEnv = ex::env_of_t<Throwing>;     // expected-error@*:* {{get_env must be noexcept}}
using InvalidEnv  = ex::env_of_t<NonQueryable>; // expected-error@*:* {{get_env must return a queryable type}}
ex::prop<NotCallable, int> p;                   // expected-error@*:* {{the query tag must be callable}}
