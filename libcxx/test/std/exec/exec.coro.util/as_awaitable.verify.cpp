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

// [exec.as.awaitable]

#include <coroutine>
#include <execution>
#include <utility>

namespace ex = std::execution;

struct Promise : ex::with_awaitable_senders<Promise> {};

struct Invalid {
  int as_awaitable(Promise&);
};

using Result =
    decltype(ex::as_awaitable(Invalid{}, std::declval<Promise&>())); // expected-error@*:* {{must return an awaitable}}

struct Transform {
  int await_transform(std::suspend_never);
};

struct Custom {
  std::suspend_never as_awaitable(Transform&);
};

using Transformed =
    decltype(ex::as_awaitable(Custom{}, std::declval<Transform&>())); // expected-error@*:* {{must return an awaitable}}
