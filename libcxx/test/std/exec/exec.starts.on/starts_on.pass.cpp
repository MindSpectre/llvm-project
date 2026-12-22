//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.starts.on] Transformation, attributes, scheduling failures and customization.

#include <cassert>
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

namespace {
template <class Receiver>
struct Operation {
  using operation_state_concept = ex::operation_state_tag;
  int id;
  Receiver rcvr;
  constexpr void start() & noexcept {
    if (id < 0)
      ex::set_error(std::move(rcvr), 7L);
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
  constexpr Destination query(ex::get_completion_domain_t<set_value_t>) const noexcept { return {}; }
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

struct MutableScheduler : Scheduler {
  constexpr Task schedule() noexcept { return {id}; }
};
static_assert(ex::sender_in<decltype(ex::starts_on(MutableScheduler{}, ex::just())), ex::env<>>);

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  constexpr void set_value(int n) && noexcept { result = n; }
  constexpr void set_error(long n) && noexcept { result = -n; }
};

struct Domain {
  template <ex::sender S>
    requires std::is_same_v<ex::tag_of_t<S>, ex::starts_on_t>
  static constexpr auto transform_sender(set_value_t, S&& s, const auto&) {
    auto&& [tag, sch, child] = s;
    return ex::starts_on(sch, ex::just(child.value + 1));
  }
};

struct Forward : std::forwarding_query_t {};
struct Local {};

struct Child {
  using sender_concept = ex::sender_tag;
  int value;
  struct Attributes {
    constexpr int query(Forward) const noexcept { return 12; }
    constexpr int query(Local) const noexcept { return 3; }
    constexpr Domain query(ex::get_completion_domain_t<>) const noexcept { return {}; }
  };
  constexpr Attributes get_env() const noexcept { return {}; }

  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(int)>{};
  }

  constexpr auto connect(auto rcvr) const noexcept { return ex::connect(ex::just(value), std::move(rcvr)); }
};

struct ExplicitCopy : Child {
  constexpr ExplicitCopy() : Child{11} {}
  explicit constexpr ExplicitCopy(const ExplicitCopy&) = default;
  constexpr ExplicitCopy(ExplicitCopy&&)               = default;
};

template <class Attrs>
concept HasLocal = requires(Attrs attrs) { attrs.query(Local{}); };

template <class S>
concept CanTransform =
    requires(S&& s) { ex::starts_on.transform_sender(ex::set_value, std::forward<S>(s), ex::env<>{}); };

using Input = decltype(ex::just(std::make_unique<int>(42)));
static_assert(!std::is_invocable_v<ex::starts_on_t, int, Input>);
static_assert(!std::is_invocable_v<ex::starts_on_t, Scheduler, int>);
static_assert(!std::is_invocable_v<ex::starts_on_t, Scheduler>);
static_assert(!std::is_invocable_v<ex::starts_on_t, Scheduler, Input&>);
static_assert(!CanTransform<int>);
static_assert(!CanTransform<Input>);
using MoveOnly = decltype(ex::starts_on(Scheduler{}, std::declval<Input>()));
static_assert(CanTransform<MoveOnly>);
static_assert(!CanTransform<MoveOnly&>);
using Scheduled = decltype(ex::starts_on(Scheduler{}, ex::read_env(ex::get_scheduler)));
static_assert(ex::sender_in<Scheduled, ex::env<>>);
using Invalid = decltype(ex::starts_on(Scheduler{}, ex::read_env(ex::get_delegation_scheduler)));
static_assert(!ex::sender_in<Invalid, ex::env<>>);

constexpr bool test() {
  Scheduler sch{1};
  const auto sender = ex::starts_on(sch, ex::just(42));
  static_assert(std::is_same_v<ex::tag_of_t<decltype(sender)>, ex::starts_on_t>);
  auto& [tag, scheduler, child] = sender;
  assert(scheduler == sch);
  static_assert(std::is_same_v<ex::tag_of_t<decltype(child)>, ex::just_t>);
  using Sigs = ex::completion_signatures<set_value_t(int), set_error_t(long)>;
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(sender)&>, Sigs>);
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(sender)&, ex::env<>>, Sigs>);
  auto attrs = ex::get_env(sender);
  assert(ex::get_completion_scheduler<set_value_t>(attrs) == sch);
  assert(ex::get_completion_scheduler<set_value_t>(attrs, ex::env<>{}) == sch);
  assert(ex::get_completion_scheduler<set_error_t>(attrs, ex::env<>{}).id == -1);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_value_t>(attrs, ex::env<>{})), Destination>);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_error_t>(attrs, ex::env<>{})), Failure>);
  static_assert(!std::is_invocable_v<ex::get_completion_domain_t<set_stopped_t>, decltype(attrs), ex::env<>>);
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<set_stopped_t>, decltype(attrs), ex::env<>>);
  auto transformed = ex::starts_on.transform_sender(ex::set_value, sender, ex::env<>{});
  static_assert(std::is_same_v<ex::tag_of_t<decltype(transformed)>, ex::let_value_t>);
  int result = 0;
  auto op    = ex::connect(sender, Receiver{result});
  assert(result == 0);
  ex::start(op);
  assert(result == 42);

  struct DelegatingReceiver : Receiver {
    constexpr auto get_env() const noexcept { return ex::prop{ex::get_delegation_scheduler, Scheduler{9}}; }
  };
  auto query    = ex::read_env([](const auto& env) noexcept -> decltype(ex::get_delegation_scheduler(env).id) {
    assert(ex::get_delegation_scheduler(env).id == 9);
    return ex::get_scheduler(env).id;
  });
  auto query_op = ex::connect(ex::starts_on(sch, query), DelegatingReceiver{{result}});
  ex::start(query_op);
  assert(result == sch.id);

  auto mixed = ex::starts_on(sch, ex::just_error(42));
  static_assert(
      !std::is_invocable_v<ex::get_completion_scheduler_t<set_error_t>, ex::env_of_t<decltype(mixed)>, ex::env<>>);

  auto external = ex::starts_on(sch, ex::schedule(Scheduler{3}));
  assert(ex::get_completion_scheduler<set_value_t>(ex::get_env(external)).id == 3);

  auto copied    = ex::starts_on(sch, ExplicitCopy{});
  auto lowered   = ex::starts_on.transform_sender(ex::set_value, copied, ex::env<>{});
  auto copied_op = ex::connect(std::move(lowered), Receiver{result});
  ex::start(copied_op);
  assert(result == 11);

  auto customized = ex::starts_on(sch, Child{8});
  auto forwarded  = ex::get_env(customized);
  assert(forwarded.query(Forward{}) == 12);
  static_assert(!HasLocal<decltype(forwarded)>);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<>(forwarded, ex::env<>{})), Domain>);
  auto custom_op = ex::connect(customized, Receiver{result});
  ex::start(custom_op);
  assert(result == 9);

  bool started = false;
  auto fail    = ex::starts_on(Scheduler{-2}, ex::then(ex::just(), [&]() noexcept {
                              started = true;
                              return 1;
                               }));
  auto fail_op = ex::connect(std::move(fail), Receiver{result});
  ex::start(fail_op);
  assert(!started);
  assert(result == -7);
  return true;
}

int main(int, char**) {
  static_assert(test());
  test();
  return 0;
}
