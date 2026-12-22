//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.into.variant] [exec.snd.general] Completion attributes.

#include <cassert>
#include <execution>
#include <type_traits>

namespace ex = std::execution;
using ex::set_error_t;
using ex::set_value_t;

struct Scheduler {
  using scheduler_concept = ex::scheduler_tag;
  int id;
  constexpr auto schedule() const noexcept { return ex::just(); }
  constexpr auto query(ex::get_forward_progress_guarantee_t) const noexcept {
    return ex::forward_progress_guarantee::weakly_parallel;
  }
  bool operator==(const Scheduler&) const = default;
};

struct Forward : std::forwarding_query_t {};
struct Local {};
struct Value {};
struct Error {};

struct Attributes {
  constexpr int query(Forward) const noexcept { return 42; }
  constexpr int query(Local) const noexcept { return 43; }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_value_t>) const noexcept { return {1}; }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_error_t>) const noexcept { return {2}; }
  constexpr Value query(ex::get_completion_domain_t<set_value_t>) const noexcept { return {}; }
  constexpr Error query(ex::get_completion_domain_t<set_error_t>) const noexcept { return {}; }
};

template <class... Sigs>
struct Sender {
  using sender_concept = ex::sender_tag;
  constexpr Attributes get_env() const noexcept { return {}; }
  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<Sigs...>{};
  }
};

template <class Attrs>
concept HasLocal = requires(Attrs attrs) { attrs.query(Local{}); };

struct Throwing {
  Throwing(const Throwing&) noexcept = default;
  Throwing(Throwing&&) noexcept(false);
};

constexpr bool test() {
  ex::env<> env;
  auto attrs = ex::get_env(Sender<set_value_t(int), set_error_t(Throwing&)>{} | ex::into_variant);
  assert(attrs.query(Forward{}) == 42);
  static_assert(!HasLocal<decltype(attrs)>);
  assert(ex::get_completion_scheduler<set_value_t>(attrs, env) == Scheduler{1});
  assert(ex::get_completion_scheduler<set_error_t>(attrs, env) == Scheduler{2});
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_error_t>(attrs, env)), Error>);

  auto converted = ex::get_env(Sender<set_value_t(Throwing&)>{} | ex::into_variant);
  assert(ex::get_completion_scheduler<set_error_t>(converted, env) == Scheduler{1});
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_error_t>(converted, env)), Value>);

  auto both = ex::get_env(Sender<set_value_t(Throwing&), set_error_t(int)>{} | ex::into_variant);
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<set_error_t>, decltype(both), ex::env<>>);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_error_t>(both, env)),
                               ex::indeterminate_domain<Value, Error>>);
  return true;
}

int main(int, char**) {
  static_assert(test());
  test();
  return 0;
}
