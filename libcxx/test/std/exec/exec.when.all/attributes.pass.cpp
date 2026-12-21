//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads
// REQUIRES: std-at-least-c++26

// [exec.snd.general] [exec.when.all] Completion attributes.

#include <cassert>
#include <execution>
#include <stop_token>
#include <type_traits>

namespace ex = std::execution;
using ex::set_error_t;
using ex::set_stopped_t;
using ex::set_value_t;

struct Read : std::forwarding_query_t {};
struct Local {};
struct A {};
struct B {};

template <class Domain, class... Sigs>
struct Sender {
  using sender_concept = ex::sender_tag;
  struct Attributes {
    constexpr int query(Read) const noexcept { return 42; }
    constexpr int query(Local) const noexcept { return 43; }
    template <class Tag>
    constexpr Domain query(ex::get_completion_domain_t<Tag>) const noexcept {
      return {};
    }
  };
  constexpr Attributes get_env() const noexcept { return {}; }
  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<Sigs...>{};
  }
};

template <class Attrs, class Q>
concept HasQuery = requires(Attrs attrs) { attrs.query(Q{}); };

// A scheduler copy must not throw, but need not be declared noexcept.
struct Scheduler {
  using scheduler_concept = ex::scheduler_tag;
  Scheduler()             = default;
  Scheduler(const Scheduler&) {}
  Scheduler& operator=(const Scheduler&)  = default;
  bool operator==(const Scheduler&) const = default;
  auto schedule() const noexcept { return ex::just(); }
  auto query(ex::get_forward_progress_guarantee_t) const noexcept {
    return ex::forward_progress_guarantee::weakly_parallel;
  }
};

struct Borrowed : Sender<A, set_value_t()> {
  auto get_env() const noexcept { return ex::prop{ex::get_completion_scheduler<set_value_t>, Scheduler{}}; }
};

struct Dependent {
  using sender_concept = ex::sender_tag;
  template <class, class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t()>{};
  }
};

template <class... Errors>
struct ErrorsOn {
  using sender_concept = ex::sender_tag;
  ex::run_loop& loop;
  struct Attributes {
    ex::run_loop& loop;
    auto query(ex::get_completion_scheduler_t<set_error_t>) const noexcept { return loop.get_scheduler(); }
  };
  auto get_env() const noexcept { return Attributes{loop}; }
  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_error_t(Errors)...>{};
  }
};

struct SplitChannels {
  using sender_concept = ex::sender_tag;
  ex::run_loop& left;
  ex::run_loop& right;
  struct Attributes {
    ex::run_loop& left;
    ex::run_loop& right;
    auto query(ex::get_completion_scheduler_t<set_value_t>) const noexcept { return left.get_scheduler(); }
    auto query(ex::get_completion_scheduler_t<set_stopped_t>) const noexcept { return right.get_scheduler(); }
  };
  auto get_env() const noexcept { return Attributes{left, right}; }
  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(), set_stopped_t()>{};
  }
};

struct StopAware {
  using sender_concept = ex::sender_tag;
  ex::run_loop& stoppable;
  ex::run_loop& unstoppable;
  struct Attributes {
    ex::run_loop& stoppable;
    ex::run_loop& unstoppable;
    template <class Env>
    auto query(ex::get_completion_scheduler_t<set_value_t>, const Env& env) const noexcept {
      return (std::get_stop_token(env).stop_possible() ? stoppable : unstoppable).get_scheduler();
    }
  };
  auto get_env() const noexcept { return Attributes{stoppable, unstoppable}; }
  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t()>{};
  }
};

int main(int, char**) {
  ex::env<> env;
  auto borrowed = ex::get_env(ex::when_all(Borrowed{}));
  static_assert(std::is_same_v<decltype(ex::get_completion_scheduler<set_value_t>(borrowed, env)), Scheduler>);

  Sender<A, set_value_t(int)> a;
  Sender<B, set_value_t(), set_error_t(int)> b;
  auto one = ex::get_env(ex::when_all(a));
  assert(one.query(Read{}) == 42);
  static_assert(!HasQuery<decltype(one), Local>);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_value_t>(one, env)), A>);
  static_assert(!std::is_invocable_v<ex::get_completion_domain_t<set_error_t>, decltype(one), ex::env<>>);

  auto both = ex::get_env(ex::when_all(a, b));
  static_assert(!HasQuery<decltype(both), Read>);
  static_assert(
      std::is_same_v<decltype(ex::get_completion_domain<set_value_t>(both, env)), ex::indeterminate_domain<A, B>>);
  static_assert(
      std::is_same_v<decltype(ex::get_completion_domain<set_error_t>(both, env)), ex::indeterminate_domain<A, B>>);

  ex::run_loop left, right;
  auto first      = ex::schedule(left.get_scheduler());
  auto second     = ex::schedule(right.get_scheduler());
  auto stop_aware = ex::get_env(ex::when_all(StopAware{left, right}));
  assert(ex::get_completion_scheduler<set_value_t>(stop_aware, env) == left.get_scheduler());

  auto transformed = first | ex::then([]() noexcept { return 1; });
  using Joined     = decltype(ex::when_all(transformed));
  static_assert(std::is_same_v<ex::completion_signatures_of_t<Joined>,
                               ex::completion_signatures<set_value_t(int), set_stopped_t()>>);
  auto handled =
      transformed | ex::upon_error([](int) noexcept { return 2; }) | ex::upon_stopped([]() noexcept { return 3; });
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(ex::when_all(handled))>,
                               ex::completion_signatures<set_value_t(int)>>);
  using Unknown = decltype(ex::when_all(Dependent{} | ex::then([]() noexcept {})));
  static_assert(ex::dependent_sender<Unknown>);

  auto single = ex::get_env(ex::when_all(first));
  assert(ex::get_completion_scheduler<set_value_t>(single, env) == left.get_scheduler());
  assert(ex::get_completion_scheduler<set_stopped_t>(single, env) == left.get_scheduler());
  auto pair = ex::get_env(ex::when_all(first, second));
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<set_value_t>, decltype(pair), ex::env<>>);
  // A prior inline error is delivered by the last arrival. Both channels
  // of one run_loop schedule sender complete on the same loop.
  auto failed = ex::when_all(ex::just_error(1), first);
  assert(ex::get_completion_scheduler<set_error_t>(ex::get_env(failed), ex::env<>{}) == left.get_scheduler());

  // Equal scheduler types do not identify a loop across different children
  // or across independent channels of a sender.
  auto either = ex::get_env(ex::when_all(ex::just_error(1), first, second));
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<set_error_t>, decltype(either), ex::env<>>);
  auto split = ex::get_env(ex::when_all(ex::just_error(1), SplitChannels{left, right}));
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<set_error_t>, decltype(split), ex::env<>>);

  auto inline_attrs = ex::get_env(ex::when_all(ex::just(), ex::just(1)));
  auto start_env    = ex::prop{ex::get_scheduler, right.get_scheduler()};
  assert(ex::get_completion_scheduler<set_value_t>(inline_attrs, start_env) == right.get_scheduler());
  // Multiple errors from the same child use a single completion scheduler.
  auto errors = ex::get_env(ex::when_all(ErrorsOn<int, double>{left}));
  assert(ex::get_completion_scheduler<set_error_t>(errors, env) == left.get_scheduler());

  // Retrying without an environment must not discard the dependent child.
  auto dependent = ex::get_env(ex::when_all(Dependent{}, ErrorsOn<int>{left}));
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<set_error_t>, decltype(dependent), ex::env<>>);
  return 0;
}
