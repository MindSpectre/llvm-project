//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.let] Propagate the selected scheduler or domain into the returned sender.

#include <cassert>
#include <execution>
#include <type_traits>
#include <utility>

namespace ex = std::execution;
using ex::set_error_t;
using ex::set_value_t;

struct Domain {};
struct InnerDomain {};
struct ErrorDomain {};
struct Local {};
struct Forward : std::forwarding_query_t {};

struct Scheduler {
  using scheduler_concept = ex::scheduler_tag;
  int id;
  constexpr auto schedule() const noexcept { return ex::just(); }
  constexpr ex::forward_progress_guarantee query(ex::get_forward_progress_guarantee_t) const noexcept {
    return ex::forward_progress_guarantee::weakly_parallel;
  }
  constexpr Domain query(ex::get_domain_t) const noexcept { return {}; }
  bool operator==(const Scheduler&) const = default;
};

template <bool HasScheduler>
struct Attributes {
  constexpr int query(Forward) const noexcept { return 42; }
  constexpr int query(Local) const noexcept { return 43; }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_value_t>) const noexcept
    requires HasScheduler
  {
    return {1};
  }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_error_t>) const noexcept { return {2}; }
  constexpr Domain query(ex::get_completion_domain_t<set_value_t>) const noexcept { return {}; }
  constexpr ErrorDomain query(ex::get_completion_domain_t<set_error_t>) const noexcept { return {}; }
};

template <bool HasScheduler>
struct Child {
  using sender_concept = ex::sender_tag;
  constexpr Attributes<HasScheduler> get_env() const noexcept { return {}; }
  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(int), set_value_t(const int&), set_error_t(int)>{};
  }
  template <class R>
  constexpr auto connect(R r) const noexcept {
    return ex::connect(ex::just(7), std::move(r));
  }
};

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  constexpr void set_value(int n) && noexcept { result = n; }
  constexpr void set_error(int) && noexcept { assert(false); }
  constexpr auto get_env() const noexcept {
    return ex::env{ex::prop{ex::get_start_scheduler, Scheduler{3}}, Attributes<false>{}};
  }
};

template <class Attrs>
concept HasLocal = requires(Attrs attrs) { attrs.query(Local{}); };

template <bool HasScheduler>
constexpr bool test() {
  int result  = 0;
  auto sender = ex::let_value(Child<HasScheduler>{}, [](int& n) noexcept {
    return ex::read_env(
        [](const auto& env) noexcept
          requires requires {
            env.query(Forward{});
            ex::get_start_scheduler(env);
          }
        {
          static_assert(!HasLocal<decltype(env)>);
          static_assert(std::is_same_v<decltype(ex::get_domain(env)), Domain>);
          assert(ex::get_start_scheduler(env) == Scheduler{HasScheduler ? 1 : 3});
          return env.query(Forward{});
        }) |
        ex::then([&n](int k) noexcept { return n + k; });
  });
  auto op     = ex::connect(sender, Receiver{result});
  ex::start(op);
  assert(result == 49);
  return true;
}

struct Returned {
  using sender_concept = ex::sender_tag;
  struct Attrs {
    constexpr InnerDomain query(ex::get_completion_domain_t<set_value_t>) const noexcept { return {}; }
  };
  constexpr Attrs get_env() const noexcept { return {}; }
  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(long)>{};
  }
  template <class R>
  constexpr auto connect(R r) const noexcept {
    return ex::connect(ex::just(7L), std::move(r));
  }
};

constexpr bool test_attrs() {
  ex::env<> env;
  auto sender = ex::let_value(Child<true>{}, [](int&) noexcept { return Returned{}; });
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(sender)>,
                               ex::completion_signatures<set_value_t(long), set_error_t(int)>>);
  auto attrs = ex::get_env(sender);
  assert(attrs.query(Forward{}) == 42);
  static_assert(!HasLocal<decltype(attrs)>);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_value_t>(attrs, env)), InnerDomain>);
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<set_value_t>, decltype(attrs), ex::env<>>);
  assert(ex::get_completion_scheduler<set_error_t>(attrs, env) == Scheduler{2});
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_error_t>(attrs, env)), ErrorDomain>);
  static_assert(!std::is_invocable_v<ex::get_completion_domain_t<ex::set_stopped_t>, decltype(attrs), ex::env<>>);

  auto throwing = ex::get_env(ex::let_value(Child<true>{}, [](int&) { return ex::just(); }));
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<set_error_t>(throwing, env)),
                               ex::indeterminate_domain<Domain, ErrorDomain>>);
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<set_error_t>, decltype(throwing), ex::env<>>);
  assert(ex::get_completion_scheduler<set_value_t>(throwing, env) == Scheduler{1});
  return true;
}

int main(int, char**) {
  static_assert(test_attrs());
  test_attrs();
  static_assert(test<true>());
  static_assert(test<false>());
  test<true>();
  test<false>();
  return 0;
}
