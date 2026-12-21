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

// [exec.schedule], [exec.queries] mandates

#include <execution>

namespace ex = std::execution;

struct Sender {
  using sender_concept = ex::sender_tag;
};

struct Scheduler {
  using scheduler_concept = ex::scheduler_tag;
  Sender schedule() const noexcept;
  ex::forward_progress_guarantee query(ex::get_forward_progress_guarantee_t) const;
  friend bool operator==(Scheduler, Scheduler) noexcept = default;
};

struct LvalueOnly : Scheduler {
  Sender schedule() & noexcept;
};

struct Temporary {
  struct Wrapper {
    LvalueOnly& query(ex::get_completion_scheduler_t<ex::set_value_t>) const noexcept;
  };
  Wrapper query(ex::get_scheduler_t) const noexcept;
};

struct Domain {
  Domain();
};

struct Throwing {
  Domain query(ex::get_domain_t) const;
  Domain query(ex::get_completion_domain_t<>) const;
  Scheduler query(ex::get_scheduler_t) const;
  Scheduler query(ex::get_start_scheduler_t) const;
  Scheduler query(ex::get_delegation_scheduler_t) const;
  Scheduler query(ex::get_completion_scheduler_t<ex::set_value_t>) const;
  int query(ex::get_await_completion_adaptor_t) const;
};

struct BadResult {
  int schedule() const noexcept;
  int query(ex::get_start_scheduler_t) const noexcept;
  int query(ex::get_delegation_scheduler_t) const noexcept;
  int query(ex::get_completion_scheduler_t<ex::set_value_t>) const noexcept;
};

void test() {
  ex::get_scheduler(Temporary{}); // expected-error@*:* {{get_scheduler must return a scheduler}}
  LvalueOnly sch;
  // The fallback copies its argument, so the result must also be a scheduler as an rvalue.
  ex::get_completion_scheduler<ex::set_error_t>(
      sch, ex::env<>{});     // expected-error@*:* {{get_completion_scheduler must return a scheduler}}
  ex::schedule(BadResult{}); // expected-error@*:* {{schedule must return a sender}}
  ex::get_forward_progress_guarantee(
      Scheduler{});                         // expected-error@*:* {{get_forward_progress_guarantee must be noexcept}}
  ex::get_domain(Throwing{});               // expected-error@*:* {{get_domain must be noexcept}}
  ex::get_completion_domain<>(Throwing{});  // expected-error@*:* {{get_completion_domain must be noexcept}}
  ex::get_scheduler(Throwing{});            // expected-error@*:* {{get_scheduler must be noexcept}}
  ex::get_start_scheduler(Throwing{});      // expected-error@*:* {{get_start_scheduler must be noexcept}}
  ex::get_delegation_scheduler(Throwing{}); // expected-error@*:* {{get_delegation_scheduler must be noexcept}}
  ex::get_completion_scheduler<ex::set_value_t>(
      Throwing{});                              // expected-error@*:* {{get_completion_scheduler must be noexcept}}
  ex::get_await_completion_adaptor(Throwing{}); // expected-error@*:* {{get_await_completion_adaptor must be noexcept}}
  ex::get_start_scheduler(BadResult{});         // expected-error@*:* {{get_start_scheduler must return a scheduler}}
  ex::get_delegation_scheduler(BadResult{}); // expected-error@*:* {{get_delegation_scheduler must return a scheduler}}
  ex::get_completion_scheduler<ex::set_value_t>(
      BadResult{}); // expected-error@*:* {{get_completion_scheduler must return a scheduler}}
}
