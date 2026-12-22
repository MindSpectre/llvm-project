//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.continues.on] Sender structure, completion signatures and attributes.

#include <cassert>
#include <exception>
#include <execution>
#include <memory>
#include <type_traits>
#include <utility>

namespace ex = std::execution;
using ex::set_error_t;
using ex::set_stopped_t;
using ex::set_value_t;

struct Destination {};
struct Failure {};

struct Scheduler {
  using scheduler_concept = ex::scheduler_tag;
  int id;
  bool fail;
  constexpr bool operator==(const Scheduler&) const = default;
  constexpr auto query(ex::get_forward_progress_guarantee_t) const noexcept {
    return ex::forward_progress_guarantee::weakly_parallel;
  }
  constexpr Destination query(ex::get_completion_domain_t<set_value_t>) const noexcept { return {}; }
  constexpr Failure query(ex::get_completion_domain_t<set_error_t>) const noexcept { return {}; }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_value_t>) const noexcept { return *this; }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_error_t>) const noexcept { return {9, false}; }

  template <class Receiver>
  struct Operation {
    using operation_state_concept = ex::operation_state_tag;
    bool fail;
    Receiver rcvr;

    constexpr Operation(bool b, Receiver r) : fail(b), rcvr(std::move(r)) {}
    Operation(Operation&&) = delete;
    constexpr void start() & noexcept {
      if (fail)
        ex::set_error(std::move(rcvr), 7L);
      else
        ex::set_value(std::move(rcvr));
    }
  };

  struct Task {
    using sender_concept = ex::sender_tag;
    int id;
    bool fail;
    constexpr Scheduler get_env() const noexcept { return {id, fail}; }

    template <class>
    static consteval auto get_completion_signatures() {
      return ex::completion_signatures<set_value_t(), set_error_t(long)>{};
    }

    template <class Receiver>
    constexpr auto connect(Receiver rcvr) const noexcept {
      return Operation<Receiver>{fail, std::move(rcvr)};
    }
  };

  constexpr Task schedule() const noexcept { return {id, fail}; }
};

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& result;

  constexpr void set_value(int&& n) && noexcept { result += n; }
  constexpr void set_error(long n) && noexcept { result -= n; }
};

struct Forward : std::forwarding_query_t {};
struct Local {};
struct Origin {};
struct Attributes {
  constexpr int query(Forward) const noexcept { return 42; }
  constexpr int query(Local) const noexcept { return 1; }
  constexpr Origin query(ex::get_completion_domain_t<>) const noexcept { return {}; }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_value_t>) const noexcept { return {1, false}; }
};

struct Alternatives {
  using sender_concept = ex::sender_tag;
  constexpr Attributes get_env() const noexcept { return {}; }
  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(int&), set_value_t(const int&), set_error_t(int&)>{};
  }
};

struct DependentScheduler : Scheduler {
  struct Task : Scheduler::Task {
    template <class, class Env>
    static consteval auto get_completion_signatures() {
      return ex::completion_signatures<set_value_t(), set_error_t(long)>{};
    }
  };
  constexpr Task schedule() const noexcept { return {{id, fail}}; }
};

struct DependentChild : Alternatives {
  template <class, class Env>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(int), set_error_t(int)>{};
  }
};

// Either input can have environment-dependent signatures. Retrying without
// an environment cannot turn two possible error schedulers into one.
template <class Child, class Sch>
constexpr void test_dependent() {
  auto sender = ex::continues_on(Child{}, Sch{Scheduler{2, false}});
  static_assert(ex::dependent_sender<decltype(sender)>);
  using Attrs = ex::env_of_t<decltype(sender)>;
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<set_error_t>, Attrs>);
  static_assert(!std::is_invocable_v<ex::get_completion_domain_t<set_error_t>, Attrs>);
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<set_error_t>, Attrs, ex::env<>>);
  auto attrs = ex::get_env(sender);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_error_t>(attrs, ex::env<>{})),
                               ex::indeterminate_domain<Destination, Failure>>);
  assert(ex::get_completion_scheduler<set_value_t>(attrs, ex::env<>{}).id == 2);
}

template <class Env>
concept HasLocal = requires(Env env) { env.query(Local{}); };

using Input = decltype(ex::just(std::make_unique<int>(42)));
static_assert(!std::is_invocable_v<ex::continues_on_t, int, Scheduler>);
static_assert(!std::is_invocable_v<ex::continues_on_t, Input, int>);
static_assert(!std::is_invocable_v<ex::continues_on_t, int>);
static_assert(!std::is_invocable_v<ex::continues_on_t, Input&, Scheduler>);
static_assert(!std::is_invocable_v<ex::schedule_from_t, Input&>);
static_assert(!std::is_invocable_v<ex::schedule_from_t, Scheduler, Input>);

using Invalid = decltype(ex::just() | ex::then([]() -> std::unique_ptr<int>& { std::terminate(); }) |
                         ex::continues_on(Scheduler{}));
static_assert(!ex::sender_in<Invalid, ex::env<>>);

constexpr bool test() {
  test_dependent<Alternatives, DependentScheduler>();
  test_dependent<DependentChild, Scheduler>();
  Scheduler sch{2, false};
  const auto closure = ex::continues_on(sch);
  auto sender        = Alternatives{} | closure;
  static_assert(std::is_same_v<ex::tag_of_t<decltype(sender)>, ex::continues_on_t>);
  auto& [tag, scheduler, child] = sender;
  assert(scheduler == sch);
  static_assert(std::is_same_v<ex::tag_of_t<decltype(child)>, ex::schedule_from_t>);
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(sender)>,
                               ex::completion_signatures<set_value_t(int), set_error_t(int), set_error_t(long)>>);
  auto attrs = ex::get_env(sender);
  assert(attrs.query(Forward{}) == 42);
  static_assert(!HasLocal<decltype(attrs)>);
  assert(ex::get_completion_scheduler<set_value_t>(attrs, ex::env<>{}) == sch);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<>(attrs, ex::env<>{})), Destination>);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_error_t>(attrs, ex::env<>{})),
                               ex::indeterminate_domain<Destination, Failure>>);
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<set_error_t>, decltype(attrs), ex::env<>>);
  static_assert(!std::is_invocable_v<ex::get_completion_domain_t<set_stopped_t>, decltype(attrs), ex::env<>>);
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<set_stopped_t>, decltype(attrs), ex::env<>>);

  int result = 0;
  int value  = 42;
  auto ref   = ex::then(ex::just(), [&]() noexcept -> int& { return value; });
  auto op    = ex::connect(closure(ref), Receiver{result});
  static_assert(!std::is_move_constructible_v<decltype(op)>);
  assert(result == 0);
  ex::start(op);
  assert(result == 42);

  auto fail    = ex::continues_on(ex::just(2), Scheduler{3, true});
  auto failure = ex::get_env(fail);
  assert(ex::get_completion_scheduler<set_error_t>(failure, ex::env<>{}).id == 9);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_error_t>(failure, ex::env<>{})), Failure>);
  auto op2 = ex::connect(fail, Receiver{result});
  ex::start(op2);
  assert(result == 35);
  return true;
}

int main(int, char**) {
  static_assert(test());
  test();
  return 0;
}
