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

// [exec.get.domain], [exec.get.compl.domain]

#include <concepts>
#include <execution>
#include <type_traits>

namespace ex = std::execution;

using Any     = ex::get_completion_domain_t<>;
using Value   = ex::get_completion_domain_t<ex::set_value_t>;
using Error   = ex::get_completion_domain_t<ex::set_error_t>;
using Stopped = ex::get_completion_domain_t<ex::set_stopped_t>;

struct Domain {
  int i = 42;
};
struct Other {};
struct Property {};
struct Sender {
  using sender_concept = ex::sender_tag;
};

struct Scheduler {
  using scheduler_concept = ex::scheduler_tag;
  Sender schedule() const noexcept;
  ex::forward_progress_guarantee query(ex::get_forward_progress_guarantee_t) const noexcept;
  friend bool operator==(Scheduler, Scheduler) noexcept = default;
};

struct DomainScheduler : Scheduler {
  using Scheduler::query;
  Domain query(Value) const;
  template <class Env>
  auto query(Value, const Env& env) const
    requires requires { env.query(Property{}); }
  {
    static_assert(!requires { env.query(ex::get_scheduler); });
    static_assert(!requires { env.query(ex::get_domain); });
    return Other{};
  }
};

struct Attributes {
  DomainScheduler query(ex::get_completion_scheduler_t<ex::set_error_t>) const noexcept;
  Other query(Value) const;
  Domain query(Value, int&, int&&) const;
};

struct Direct : Attributes {
  using Attributes::query;
  const Domain& query(Any) const;
  Other query(Error) const;
};

struct Env {
  DomainScheduler query(ex::get_scheduler_t) const noexcept;
  int query(Property) const noexcept;
};

struct Explicit : Env {
  using Env::query;
  const Domain& query(ex::get_domain_t) const;
};

static_assert(std::forwarding_query(ex::get_domain));
static_assert(std::forwarding_query(ex::get_completion_domain<>));
static_assert(std::forwarding_query(ex::get_completion_domain<ex::set_error_t>));
static_assert(!std::invocable<Any, ex::env<>>);
static_assert(!std::invocable<Value, Scheduler>);
static_assert(!std::invocable<Stopped, Attributes, Env>);
static_assert(!std::invocable<ex::get_completion_domain_t<int>, Scheduler, Env>);
static_assert(std::same_as<std::invoke_result_t<Any, Scheduler, Env>, ex::default_domain>);
static_assert(std::same_as<std::invoke_result_t<Error, Scheduler, Env>, ex::default_domain>);
static_assert(std::same_as<std::invoke_result_t<Any, Attributes>, Other>);
static_assert(std::same_as<std::invoke_result_t<Value, Attributes, int&, int>, Domain>);
static_assert(std::same_as<std::invoke_result_t<Value, Attributes, int&, int&>, Other>);
static_assert(std::same_as<std::invoke_result_t<Error, Attributes>, Domain>);
static_assert(std::same_as<std::invoke_result_t<Error, Direct>, Other>);
static_assert(std::same_as<decltype(ex::get_domain(ex::env<>{})), ex::default_domain>);
static_assert(std::same_as<decltype(ex::get_domain(Env{})), Other>);
static_assert(std::same_as<decltype(ex::get_domain(Explicit{})), Domain>);
static_assert(noexcept(ex::get_domain(Explicit{})));
static_assert(noexcept(ex::get_completion_domain<>(Direct{})));

// Only the domain's type is queried. Its value is default-constructed.
static_assert(ex::get_domain(Explicit{}).i == 42);
static_assert(ex::get_completion_domain<>(Direct{}).i == 42);
static_assert(ex::get_completion_domain<ex::set_error_t>(Attributes{}).i == 42);
static_assert(ex::get_domain(ex::prop{ex::get_domain, Domain{0}}).i == 42);
