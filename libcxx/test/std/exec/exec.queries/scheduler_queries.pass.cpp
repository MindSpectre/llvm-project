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

// [exec.queries.expos], [exec.get.scheduler], [exec.get.start.scheduler],
// [exec.get.delegation.scheduler], [exec.get.compl.sched], [exec.get.await.adapt]

#include <cassert>
#include <concepts>
#include <execution>
#include <utility>

namespace ex = std::execution;

using Value   = ex::get_completion_scheduler_t<ex::set_value_t>;
using Error   = ex::get_completion_scheduler_t<ex::set_error_t>;
using Stopped = ex::get_completion_scheduler_t<ex::set_stopped_t>;

struct Sender {
  using sender_concept = ex::sender_tag;
};

struct Scheduler {
  using scheduler_concept = ex::scheduler_tag;
  int id;
  constexpr Sender schedule() const noexcept { return {}; }
  constexpr auto query(ex::get_forward_progress_guarantee_t) const noexcept {
    return ex::forward_progress_guarantee::concurrent;
  }
  friend constexpr bool operator==(Scheduler, Scheduler) noexcept = default;
};

struct Index {};

struct Countdown : Scheduler {
  using Scheduler::query;
  constexpr Countdown query(Value) const noexcept { return {{id > 0 ? id - 1 : 0}}; }
};

struct Linked : Scheduler {
  using Scheduler::query;
  const Linked* next;
  constexpr const Linked& query(Value) const noexcept { return next ? *next : *this; }
};

struct Borrowed : Scheduler {
  using Scheduler::query;
  Sender schedule() const& noexcept;
  Sender schedule() && = delete;
  const Borrowed* next;
  constexpr const Borrowed& query(Value) const noexcept { return next ? *next : *this; }
};

struct BorrowedAttributes {
  Borrowed& sch;
  constexpr Borrowed& query(Value) const noexcept { return sch; }
};

struct Temporary {
  constexpr Linked query(ex::get_scheduler_t) const noexcept { return {{9}, nullptr}; }
};

struct Intermediate : Scheduler {
  using Scheduler::query;
  constexpr Countdown query(Value, int&, int&&) const noexcept { return {{id}}; }
  constexpr Scheduler query(Value) const noexcept { return {42}; }
};

struct Attributes {
  Scheduler sch;
  constexpr const Scheduler& query(Value) const noexcept { return sch; }
  constexpr Intermediate query(Error) const noexcept { return {{4}}; }
  constexpr Scheduler query(Stopped, int& a, int&& b) const noexcept { return {a + b}; }
  constexpr Scheduler query(Stopped) const noexcept { return {8}; }
};

struct ViaEnv : Scheduler {
  using Scheduler::query;
  template <class Env>
  constexpr Scheduler query(Value, const Env& env) const noexcept {
    static_assert(!requires { env.query(ex::get_scheduler); });
    static_assert(!requires { env.query(ex::get_domain); });
    static_assert(noexcept(env.query(Index{}, 3)));
    return {env.query(Index{}, 3)};
  }
};

struct Env {
  Scheduler sch;
  constexpr ViaEnv query(ex::get_scheduler_t) const noexcept { return {{1}}; }
  int query(ex::get_domain_t) const noexcept;
  constexpr int query(Index, int n) const noexcept { return sch.id + n; }
  constexpr const Scheduler& query(ex::get_start_scheduler_t) const noexcept { return sch; }
  constexpr const Scheduler& query(ex::get_delegation_scheduler_t) const noexcept { return sch; }
  constexpr const int& query(ex::get_await_completion_adaptor_t) const noexcept { return sch.id; }
};

struct MutableOnly {
  Scheduler query(ex::get_scheduler_t) noexcept;
  Scheduler query(ex::get_start_scheduler_t) noexcept;
  Scheduler query(ex::get_delegation_scheduler_t) noexcept;
  Scheduler query(Value) noexcept;
  int query(ex::get_await_completion_adaptor_t) noexcept;
};

static_assert(std::forwarding_query(ex::get_scheduler));
static_assert(std::forwarding_query(ex::get_start_scheduler));
static_assert(std::forwarding_query(ex::get_delegation_scheduler));
static_assert(std::forwarding_query(ex::get_completion_scheduler<ex::set_value_t>));
static_assert(std::forwarding_query(ex::get_await_completion_adaptor));
static_assert(!std::invocable<ex::get_scheduler_t, MutableOnly&>);
static_assert(!std::invocable<ex::get_start_scheduler_t, MutableOnly&>);
static_assert(!std::invocable<ex::get_delegation_scheduler_t, MutableOnly&>);
static_assert(!std::invocable<ex::get_await_completion_adaptor_t, MutableOnly&>);
static_assert(!std::invocable<Value, MutableOnly&>);
static_assert(!std::invocable<Value, Scheduler>);
static_assert(!std::invocable<ex::get_completion_scheduler_t<void>, Scheduler, Env>);
static_assert(!std::invocable<ex::get_completion_scheduler_t<int>, Scheduler, Env>);
static_assert(!std::invocable<Error, Env, Env>);

constexpr bool test() {
  Env env{{5}};
  static_assert(noexcept(ex::get_scheduler(env)));
  static_assert(noexcept(ex::get_start_scheduler(env)));
  static_assert(noexcept(ex::get_delegation_scheduler(env)));
  static_assert(noexcept(ex::get_await_completion_adaptor(env)));
  assert(ex::get_scheduler(env).id == 8);
  assert(&ex::get_start_scheduler(env) == &env.sch);
  assert(&ex::get_delegation_scheduler(env) == &env.sch);
  assert(&ex::get_await_completion_adaptor(env) == &env.sch.id);

  // A reference into a temporary scheduler must not escape get_scheduler.
  assert(ex::get_scheduler(Temporary{}).id == 9);
  Linked last{{1}, nullptr};
  Linked first{{2}, &last};
  ex::prop borrowed{ex::get_scheduler, first};
  assert(&ex::get_scheduler(borrowed) == &last);

  // The second query adds const. Copying would lose the identity of the
  // result and produce a type that cannot be scheduled as an rvalue.
  Borrowed tail{{3}, nullptr};
  Borrowed head{{4}, &tail};
  static_assert(ex::scheduler<const Borrowed&> && !ex::scheduler<Borrowed>);
  assert(&Value{}(BorrowedAttributes{head}) == &tail);

  Attributes attrs{{7}};
  int x           = 10;
  int evaluations = 0;
  auto arg        = [&] {
    ++evaluations;
    return 2;
  };
  static_assert(noexcept(Value{}(attrs)));
  static_assert(std::same_as<decltype(Value{}(attrs.sch, env)), Scheduler>);
  assert(Value{}(attrs.sch, env).id == 7);
  assert(&Value{}(attrs, x, arg()) == &attrs.sch);
  assert(evaluations == 1);
  assert(Stopped{}(attrs, x, 2).id == 12);
  assert(Stopped{}(attrs, x, x).id == 8);
  assert(Error{}(attrs).id == 42);
  assert(Error{}(attrs, x, arg()).id == 0);
  assert(evaluations == 2);
  assert(ex::get_scheduler(ex::prop{ex::get_scheduler, attrs.sch}).id == 7);
  return true;
}

int main(int, char**) {
  assert(test());
  static_assert(test());
  return 0;
}
