//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.on] Expressions, restoration schedulers, customization and failures.

#include <cassert>
#include <execution>
#include <memory>
#include <type_traits>
#include <utility>

namespace ex = std::execution;
using ex::set_error_t;
using ex::set_stopped_t;
using ex::set_value_t;

struct Success {};
struct Failure {};

namespace {
template <class Receiver>
struct Operation {
  using operation_state_concept = ex::operation_state_tag;
  int id;
  Receiver rcvr;
  constexpr void start() & noexcept {
    if (id < 0)
      ex::set_error(std::move(rcvr), long(id));
    else
      ex::set_value(std::move(rcvr));
  }
};

} // namespace

struct Scheduler {
  using scheduler_concept = ex::scheduler_tag;
  int id;
  constexpr bool operator==(const Scheduler&) const = default;
  constexpr auto query(ex::get_forward_progress_guarantee_t) const noexcept {
    return ex::forward_progress_guarantee::weakly_parallel;
  }
  constexpr Success query(ex::get_completion_domain_t<set_value_t>) const noexcept { return {}; }
  constexpr Failure query(ex::get_completion_domain_t<set_error_t>) const noexcept { return {}; }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_value_t>) const noexcept { return *this; }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_error_t>) const noexcept { return {-1}; }

  struct Task {
    using sender_concept = ex::sender_tag;
    int id;
    constexpr Scheduler get_env() const noexcept { return {id}; }

    template <class>
    static consteval auto get_completion_signatures() {
      return ex::completion_signatures<set_value_t(), set_error_t(long)>{};
    }

    template <class Receiver>
    constexpr auto connect(Receiver rcvr) const noexcept {
      return Operation<Receiver>{id, std::move(rcvr)};
    }
  };

  constexpr Task schedule() const noexcept { return {id}; }
};

struct Env {
  int id;
  constexpr Scheduler query(ex::get_start_scheduler_t) const noexcept { return {id}; }
  constexpr Scheduler query(ex::get_scheduler_t) const noexcept { return {4}; }
};

struct Overloaded : Scheduler::Task {
  struct Attributes {
    constexpr Scheduler query(ex::get_completion_scheduler_t<set_value_t>, const Env&) const noexcept { return {3}; }
    constexpr Scheduler query(ex::get_completion_scheduler_t<set_value_t>, Env&) const noexcept { return {-4}; }
  };
  constexpr Attributes get_env() const noexcept { return {}; }
};

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  Env env;
  constexpr Env get_env() const noexcept { return env; }
  constexpr void set_value(int n) && noexcept { result = n; }
  constexpr void set_error(long n) && noexcept { result = n; }
  constexpr void set_stopped() && noexcept { result = -9; }
};

constexpr int run(auto&& sender, Env env = {1}) {
  int result = 0;
  auto op    = ex::connect(std::forward<decltype(sender)>(sender), Receiver{result, env});
  assert(result == 0);
  ex::start(op);
  return result;
}

struct MoveOnly : ex::sender_adaptor_closure<MoveOnly> {
  std::unique_ptr<int> p;
  auto operator()(auto s) && {
    return std::move(s) | ex::then([q = std::move(p)](int n) noexcept { return n + *q; });
  }
};

struct Uncallable : ex::sender_adaptor_closure<Uncallable> {
  template <class S>
  auto operator()(S) const {
    static_assert(false);
  }
};

struct LvalueOnly : ex::sender_adaptor_closure<LvalueOnly> {
  constexpr auto operator()(auto s) & { return s; }
};

template <class S>
concept CanTransform = requires(S&& s) { ex::on.transform_sender(ex::set_value, std::forward<S>(s), Env{}); };

using Input = decltype(ex::just(1));
using Bound = decltype(ex::on(Scheduler{}, MoveOnly{}));
static_assert(!std::is_invocable_v<ex::on_t, int, Input>);
static_assert(!std::is_invocable_v<ex::on_t, Scheduler, int>);
static_assert(!std::is_invocable_v<ex::on_t, Scheduler>);
static_assert(!std::is_invocable_v<ex::on_t, Input, Scheduler, Input>);
static_assert(!std::is_invocable_v<ex::on_t, Input, int, MoveOnly>);
static_assert(!std::is_invocable_v<ex::on_t, int, Scheduler, MoveOnly>);
static_assert(!std::is_invocable_v<ex::on_t, Scheduler, MoveOnly&>);
static_assert(!std::is_invocable_v<ex::on_t, Input, Scheduler, MoveOnly&>);
static_assert(std::is_invocable_v<ex::on_t, Scheduler, Uncallable>);
using Missing = decltype(ex::on(ex::just(1), Scheduler{}, Uncallable{}));
static_assert(!ex::sender_in<Missing, ex::env<>>);
using LvalueSender = decltype(ex::on(ex::schedule(Scheduler{}), Scheduler{}, LvalueOnly{}));
static_assert(ex::sender_in<LvalueSender&, Env>);
static_assert(!ex::sender_in<LvalueSender, Env>);
using LvalueAttrs = ex::env_of_t<LvalueSender&>;
static_assert(std::is_invocable_r_v<Scheduler, ex::get_completion_scheduler_t<set_value_t>, LvalueAttrs, Env>);
static_assert(std::is_invocable_r_v<Success, ex::get_completion_domain_t<set_value_t>, LvalueAttrs, Env>);
static_assert(!std::is_invocable_v<Bound&, Input>);
static_assert(std::is_invocable_v<Bound, Input>);
static_assert(!CanTransform<int>);
static_assert(!CanTransform<Input>);
static_assert(CanTransform<std::invoke_result_t<Bound, Input>>);
static_assert(!CanTransform<std::invoke_result_t<Bound, Input>&>);

struct Domain {
  template <ex::sender S>
    requires std::is_same_v<ex::tag_of_t<S>, ex::on_t>
  static constexpr auto transform_sender(set_value_t, S&&, const auto&) {
    return ex::just(37);
  }
};

struct Forward : std::forwarding_query_t {};

struct Child {
  using sender_concept = ex::sender_tag;
  struct Attributes {
    constexpr int query(Forward) const noexcept { return 12; }
    constexpr Domain query(ex::get_completion_domain_t<>) const noexcept { return {}; }
  };
  constexpr Attributes get_env() const noexcept { return {}; }

  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(int)>{};
  }
};

constexpr bool test() {
  Scheduler sch{2};
  Env env{1};
  const auto s = ex::on(sch, ex::just(42));
  using S      = decltype(s);
  static_assert(std::is_same_v<ex::tag_of_t<S>, ex::on_t>);
  auto& [tag, sched, child] = s;
  assert(sched == sch);
  static_assert(std::is_same_v<ex::tag_of_t<decltype(child)>, ex::just_t>);
  using Sigs = ex::completion_signatures<set_value_t(int), set_error_t(long)>;
  static_assert(ex::dependent_sender<S>);
  static_assert(!ex::sender_in<S, ex::env<>>);
  static_assert(!ex::sender_in<S, ex::prop<ex::get_scheduler_t, Scheduler>>);
  static_assert(std::is_same_v<ex::completion_signatures_of_t<S&, Env>, Sigs>);
  auto attrs = ex::get_env(s);
  assert(ex::get_completion_scheduler<set_value_t>(attrs, env).id == 1);
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<set_value_t>, decltype(attrs)>);
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<set_error_t>, decltype(attrs), Env>);
  static_assert(!std::is_invocable_v<ex::get_completion_domain_t<set_stopped_t>, decltype(attrs), Env>);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_value_t>(attrs, env)), Success>);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_error_t>(attrs, env)),
                               ex::indeterminate_domain<Success, Failure>>);
  auto transformed = ex::on.transform_sender(ex::set_value, s, env);
  static_assert(std::is_same_v<ex::tag_of_t<decltype(transformed)>, ex::continues_on_t>);
  assert(run(s) == 42);
  assert(run(s, Env{-5}) == -5);
  assert(run(ex::on(sch, ex::just_stopped())) == -9);
  assert(run(ex::on(sch, ex::just_error(8))) == 8);

  auto add    = ex::then([](int n) noexcept { return n + 1; });
  auto piped  = ex::just(41) | ex::on(sch, add);
  using Piped = decltype(piped);
  static_assert(ex::dependent_sender<Piped>);
  static_assert(!ex::sender_in<Piped, ex::env<>>);
  static_assert(!ex::sender_in<Piped, ex::prop<ex::get_start_scheduler_t, Scheduler>>);
  static_assert(std::is_same_v<ex::completion_signatures_of_t<Piped, Env>, Sigs>);
  assert(ex::get_completion_scheduler<set_value_t>(ex::get_env(piped), env).id == 4);
  assert(run(piped) == 42);
  auto direct               = ex::on(ex::schedule(Scheduler{3}), sch, ex::then([]() noexcept { return 17; }));
  auto& [tag2, data, input] = direct;
  auto& [dest, closure]     = data;
  assert(dest == sch);
  assert(input.id == 3);
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(direct)>, Sigs>);
  assert(ex::get_completion_scheduler<set_value_t>(ex::get_env(direct)).id == 3);
  assert(ex::get_completion_scheduler<set_value_t>(ex::get_env(direct), env).id == 3);
  // With extra environments the CPOs retry the environment-free query.
  assert(ex::get_completion_scheduler<set_value_t>(ex::get_env(direct), env, env).id == 3);
  static_assert(
      std::is_same_v<decltype(ex::get_completion_domain<set_value_t>(ex::get_env(direct), env, env)), Success>);
  assert(run(direct) == 17);

  // Transformation observes a const environment even for a mutable query argument.
  auto overloaded = ex::on(Overloaded{{3}}, sch, ex::then([]() noexcept { return 17; }));
  assert(run(overloaded) == 17);
  assert(ex::get_completion_scheduler<set_value_t>(ex::get_env(overloaded), env).id == 3);
  assert(ex::get_completion_scheduler<set_value_t>(ex::get_env(overloaded), Env{}).id == 3);

  bool called = false;
  auto f      = [&]() noexcept {
    called = true;
    return 77;
  };
  assert(run(ex::on(Scheduler{-2}, ex::just() | ex::then(f))) == -2);
  assert(!called);
  assert(run(ex::on(ex::schedule(sch), Scheduler{-3}, ex::then(f))) == -3);
  assert(!called);
  auto customized = ex::on(sch, Child{});
  assert(ex::get_env(customized).query(Forward{}) == 12);
  assert(run(customized) == 37);
  return true;
}

int main(int, char**) {
  static_assert(test());
  test();
  auto bound = ex::on(Scheduler{2}, MoveOnly{{}, std::make_unique<int>(1)});
  assert(run(ex::just(41) | std::move(bound)) == 42);
  return 0;
}
