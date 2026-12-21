//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.then] [exec.snd.general] completion attributes

#include <cassert>
#include <execution>
#include <type_traits>

namespace ex = std::execution;
using ex::set_error_t;
using ex::set_stopped_t;
using ex::set_value_t;

struct Scheduler {
  using scheduler_concept = ex::scheduler_tag;
  int id;
  constexpr auto schedule() const noexcept { return ex::just(); }
  constexpr ex::forward_progress_guarantee query(ex::get_forward_progress_guarantee_t) const noexcept {
    return ex::forward_progress_guarantee::weakly_parallel;
  }
  bool operator==(const Scheduler&) const = default;
};

struct Generic {};
struct Value {};
struct Error {};
struct Local {};
struct Forward : std::forwarding_query_t {};

struct Attributes {
  constexpr int query(Forward) const noexcept { return 42; }
  constexpr int query(Local) const noexcept { return 43; }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_value_t>) const noexcept { return {1}; }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_error_t>) const noexcept { return {2}; }
  constexpr Generic query(ex::get_completion_domain_t<>) const noexcept { return {}; }
  constexpr Value query(ex::get_completion_domain_t<set_value_t>) const noexcept { return {}; }
  constexpr Error query(ex::get_completion_domain_t<set_error_t>) const noexcept { return {}; }
};

struct Alternatives {
  using sender_concept = ex::sender_tag;
  constexpr Attributes get_env() const noexcept { return {}; }

  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(int), set_value_t(long), set_error_t(int)>{};
  }
};

template <class Attrs>
concept HasLocal = requires(Attrs attrs) { attrs.query(Local{}); };

constexpr bool test() {
  ex::env<> env;
  auto no_throw = ex::then(Alternatives{}, [](auto) noexcept { return 0; });
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(no_throw)>,
                               ex::completion_signatures<set_value_t(int), set_error_t(int)>>);
  auto attrs = ex::get_env(no_throw);
  assert(attrs.query(Forward{}) == 42);
  // With multiple environments, only the no-environment fallback is available.
  assert(ex::get_completion_scheduler<set_value_t>(attrs, env, env) == Scheduler{1});
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_value_t>(attrs, env, env)), Value>);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<>(attrs, env)), Generic>);
  static_assert(!HasLocal<decltype(attrs)>);
  assert(ex::get_completion_scheduler<set_value_t>(attrs, env) == Scheduler{1});
  assert(ex::get_completion_scheduler<set_error_t>(attrs, env) == Scheduler{2});
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_error_t>(attrs, env)), Error>);

  auto may_throw = ex::get_env(ex::then(Alternatives{}, [](auto) {}));
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<set_error_t>, decltype(may_throw), ex::env<>>);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_error_t>(may_throw, env)),
                               ex::indeterminate_domain<Value, Error>>);

  auto recovered = ex::get_env(ex::upon_error(Alternatives{}, [](int) noexcept {}));
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<set_value_t>, decltype(recovered), ex::env<>>);
  static_assert(!std::is_invocable_v<ex::get_completion_domain_t<set_error_t>, decltype(recovered), ex::env<>>);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_value_t>(recovered, env)),
                               ex::indeterminate_domain<Value, Error>>);

  auto inline_env = ex::prop{ex::get_scheduler, Scheduler{3}};
  auto throwing   = ex::get_env(ex::then(ex::just(), [] {}));
  static_assert(!std::is_invocable_v<ex::get_completion_domain_t<set_error_t>, decltype(throwing)>);
  static_assert(
      !std::is_invocable_v<ex::get_completion_domain_t<set_value_t>, decltype(throwing), ex::env<>, ex::env<>>);
  static_assert(
      !std::is_invocable_v<ex::get_completion_scheduler_t<set_value_t>, decltype(throwing), ex::env<>, ex::env<>>);
  assert(ex::get_completion_scheduler<set_error_t>(throwing, inline_env) == Scheduler{3});
  auto stopped = ex::get_env(ex::upon_stopped(ex::just_stopped(), []() noexcept {}));
  assert(ex::get_completion_scheduler<set_value_t>(stopped, inline_env) == Scheduler{3});
  static_assert(!std::is_invocable_v<ex::get_completion_domain_t<set_stopped_t>, decltype(stopped), ex::env<>>);
  return true;
}

int main(int, char**) {
  static_assert(test());
  test();
  return 0;
}
