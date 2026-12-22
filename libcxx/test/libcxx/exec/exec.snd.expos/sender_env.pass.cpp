//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.snd.expos] Environment composition and scheduler attributes.

#include <cassert>
#include <execution>
#include <type_traits>

namespace ex = std::execution;

struct Query {
  template <class E>
  constexpr auto operator()(const E& env) const noexcept -> decltype(env.query(*this)) {
    return env.query(*this);
  }
};

struct Other {};
struct Fallback {
  constexpr int query(Query) const noexcept { return 3; }
  constexpr int query(Other, int&& i) const { return i; }
};

struct Domain {};
struct Scheduler {
  using scheduler_concept = ex::scheduler_tag;
  int id;
  auto schedule() const noexcept { return ex::__not_a_sender{}; }
  constexpr ex::forward_progress_guarantee query(ex::get_forward_progress_guarantee_t) const noexcept {
    return ex::forward_progress_guarantee::parallel;
  }
  constexpr Domain query(ex::get_domain_t) const noexcept { return {}; }
  bool operator==(const Scheduler&) const = default;
};

struct Env {
  constexpr Scheduler query(ex::get_scheduler_t) const noexcept { return Scheduler{1}; }
  constexpr Domain query(ex::get_domain_t) const noexcept { return {}; }
};

struct Inline {
  constexpr auto get_env() const noexcept { return ex::__inline_attrs<ex::set_value_t>{}; }
};

constexpr bool test() {
  auto prop   = ex::__make_env(Query{}, 4);
  auto joined = ex::__join_env{prop, Fallback{}};
  static_assert(!ex::__can_query<decltype(joined), Other>);
  static_assert(!noexcept(joined.query(Other{}, 5)));
  static_assert(noexcept(joined.query(Query{})));
  assert(&joined.query(Query{}) == &prop.query(Query{}));
  assert(joined.query(Query{}) == 4);
  assert(joined.query(Other{}, 5) == 5);
  assert(ex::__query_with_default(Query{}, joined, 7) == 4);
  int value = 7;
  assert(&ex::__query_with_default(Query{}, ex::env<>{}, value) == &value);
  static_assert(std::is_same_v<decltype(ex::__query_with_default(Query{}, ex::env<>{}, 7)), int>);

  auto sch_env = ex::__sched_env{Scheduler{2}};
  static_assert(std::is_same_v<decltype(ex::get_start_scheduler(sch_env)), Scheduler>);
  static_assert(std::is_same_v<decltype(ex::get_domain(sch_env)), Domain>);
  assert(ex::get_start_scheduler(sch_env).id == 2);

  auto attrs = ex::get_env(Inline{});
  assert(ex::get_completion_scheduler<ex::set_value_t>(attrs, Env{}).id == 1);
  static_assert(!ex::__can_query<decltype(attrs), ex::get_completion_scheduler_t<ex::set_error_t>, Env>);
  static_assert(std::is_same_v<decltype(ex::__compl_domain<ex::set_value_t>(Inline{}, Env{})), Domain>);
  static_assert(
      std::is_same_v<decltype(ex::__compl_domain<ex::set_error_t>(Inline{}, Env{})), ex::indeterminate_domain<>>);
  static_assert(std::is_same_v<decltype(ex::__common_domain(Domain{}, Domain{})), Domain>);
  static_assert(std::is_same_v<decltype(ex::__common_domain(Domain{}, Other{}, Domain{})),
                               ex::indeterminate_domain<Domain, Other>>);
  return true;
}

int main(int, char**) {
  static_assert(test());
  test();
  return 0;
}
