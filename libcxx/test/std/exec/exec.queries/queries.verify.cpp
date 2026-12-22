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

// [exec.fwd.env], [exec.get.allocator], [exec.get.scheduler.allocator], [exec.get.stop.token]

#include <execution>
#include <memory>
#include <stop_token>

#include "test_macros.h"

struct Throwing {
  bool query(std::forwarding_query_t) const;
  std::allocator<int> query(std::get_allocator_t) const;
  std::allocator<int> query(std::get_scheduler_allocator_t) const;
};

struct BadResult {
  int query(std::forwarding_query_t) const noexcept;
  int query(std::get_allocator_t) const noexcept;
  int query(std::get_scheduler_allocator_t) const noexcept;
};

void test() {
  std::forwarding_query(Throwing{});        // expected-error@*:* {{forwarding_query must be noexcept}}
  std::forwarding_query(BadResult{});       // expected-error@*:* {{forwarding_query must return bool}}
  std::get_allocator(Throwing{});           // expected-error@*:* {{get_allocator must be noexcept}}
  std::get_allocator(BadResult{});          // expected-error@*:* {{get_allocator must return a simple allocator}}
  std::get_scheduler_allocator(Throwing{}); // expected-error@*:* {{get_scheduler_allocator must be noexcept}}
  std::get_scheduler_allocator(
      BadResult{}); // expected-error@*:* {{get_scheduler_allocator must return a simple allocator}}
}

#ifndef TEST_HAS_NO_THREADS
struct ThrowingToken {
  std::never_stop_token query(std::get_stop_token_t) const;
};

struct BadToken {
  int query(std::get_stop_token_t) const noexcept;
};

using T = std::stop_token_of_t<ThrowingToken>; // expected-error@*:* {{get_stop_token must be noexcept}}
using U = std::stop_token_of_t<BadToken>;      // expected-error@*:* {{get_stop_token must return a stoppable token}}
#endif
