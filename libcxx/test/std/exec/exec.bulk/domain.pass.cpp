//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.bulk] [exec.snd.general] domain selection and completion attributes

#include <cassert>
#include <concepts>
#include <execution>
#include <type_traits>
#include <utility>

namespace ex = std::execution;
using ex::set_error_t;
using ex::set_value_t;

template <class Tag>
struct Domain {
  template <class S>
    requires std::same_as<ex::tag_of_t<S>, Tag>
  static constexpr auto transform_sender(set_value_t, S&& sender, const auto&) {
    auto [tag, data, child]   = std::forward<S>(sender);
    auto& [policy, shape, fn] = data;
    if constexpr (std::copy_constructible<ex::sequenced_policy>) {
      static_assert(std::same_as<decltype(policy), ex::sequenced_policy>);
    } else {
      static_assert(std::same_as<decltype(policy), const ex::sequenced_policy&>);
      assert(&policy == &ex::seq);
    }
    assert(shape == 4);
    return ex::then(ex::just(36), [f = std::move(fn), n = shape](int x) noexcept {
      if constexpr (std::same_as<Tag, ex::bulk_chunked_t>) {
        f(0, 2, x);
        f(2, n, x);
      } else {
        for (int i = 0; i < n; ++i)
          f(int(i), x);
      }
      return x;
    });
  }
};

template <class Tag>
struct Child {
  using sender_concept = ex::sender_tag;
  constexpr auto get_env() const noexcept { return ex::prop{ex::get_completion_domain<>, Domain<Tag>{}}; }
  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(int)>{};
  }
};

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& value;
  constexpr void set_value(int n) && noexcept { value += n; }
};

template <class Tag>
constexpr bool test_customization() {
  int result = 0;
  auto add   = [](int i, int& x) noexcept { x += i; };
  // The domain can intercept bulk directly or customize the lowered bulk_chunked.
  auto sender = Child<Tag>{} | ex::bulk(ex::seq, 4, add);
  static_assert(std::same_as<ex::tag_of_t<decltype(sender)>, ex::bulk_t>);
  auto lowered = ex::bulk.transform_sender(ex::set_value, sender, ex::env<>{});
  static_assert(std::same_as<ex::tag_of_t<decltype(lowered)>, ex::bulk_chunked_t>);
  auto op = ex::connect(sender, Receiver{result});
  assert(result == 0);
  ex::start(op);
  assert(result == 42);
  return true;
}

template <class S>
concept CanLower = requires(S s) { ex::bulk.transform_sender(ex::set_value, s, ex::env<>{}); };
static_assert(!CanLower<decltype(ex::just())>);

struct QualifiedChild {
  using sender_concept = ex::sender_tag;
  template <class Self>
  using Result = std::conditional_t<std::is_lvalue_reference_v<Self>, int, long>;

  template <class Self>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(Result<Self>)>{};
  }
  template <class Self>
  constexpr auto connect(this Self&&, auto receiver) {
    return ex::connect(ex::just(Result<Self>{}), std::move(receiver));
  }
};

constexpr bool test_child_category() {
  auto noop      = [](auto...) noexcept {};
  auto bulk      = ex::bulk(QualifiedChild{}, ex::seq, 1, noop);
  auto chunked   = ex::bulk_chunked(QualifiedChild{}, ex::seq, 1, noop);
  auto unchunked = ex::bulk_unchunked(QualifiedChild{}, ex::seq, 1, noop);
  using Lvalue   = ex::completion_signatures<set_value_t(int)>;
  using Rvalue   = ex::completion_signatures<set_value_t(long)>;
  static_assert(std::same_as<ex::completion_signatures_of_t<decltype(bulk)&>, Rvalue>);
  static_assert(std::same_as<ex::completion_signatures_of_t<decltype(bulk)&, ex::env<>>, Rvalue>);
  static_assert(std::same_as<ex::completion_signatures_of_t<decltype(chunked)&>, Lvalue>);
  static_assert(std::same_as<ex::completion_signatures_of_t<decltype(unchunked)&>, Lvalue>);

  // Lowering moves the child even when the original bulk sender is an lvalue.
  const auto sender = ex::bulk(QualifiedChild{}, ex::seq, 1, [](int, long& n) noexcept { n = 42; });
  static_assert(std::same_as<ex::completion_signatures_of_t<decltype(sender)&>, Rvalue>);
  int result = 0;
  auto op    = ex::connect(sender, Receiver{result});
  ex::start(op);
  assert(result == 42);
  return true;
}

struct Scheduler {
  using scheduler_concept = ex::scheduler_tag;
  int id;
  constexpr auto schedule() const noexcept { return ex::just(); }
  constexpr ex::forward_progress_guarantee query(ex::get_forward_progress_guarantee_t) const noexcept {
    return ex::forward_progress_guarantee::weakly_parallel;
  }
  bool operator==(const Scheduler&) const = default;
};

struct Value {};
struct Error {};
struct Attributes {
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_value_t>) const noexcept { return {1}; }
  constexpr Scheduler query(ex::get_completion_scheduler_t<set_error_t>) const noexcept { return {2}; }
  constexpr Value query(ex::get_completion_domain_t<set_value_t>) const noexcept { return {}; }
  constexpr Error query(ex::get_completion_domain_t<set_error_t>) const noexcept { return {}; }
};

struct Alternatives {
  using sender_concept = ex::sender_tag;
  constexpr Attributes get_env() const noexcept { return {}; }
  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<set_value_t(int), set_error_t(long)>{};
  }
};

constexpr bool test_attributes(auto algo) {
  ex::env<> env;
  auto attrs = ex::get_env(algo(Alternatives{}, ex::seq, 1, [](auto...) noexcept {}));
  assert(ex::get_completion_scheduler<set_value_t>(attrs, env) == Scheduler{1});
  assert(ex::get_completion_scheduler<set_error_t>(attrs, env) == Scheduler{2});
  static_assert(std::same_as<decltype(ex::get_completion_domain<set_error_t>(attrs, env)), Error>);
  auto throwing = ex::get_env(algo(Alternatives{}, ex::seq, 1, [](auto...) {}));
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<set_error_t>, decltype(throwing), ex::env<>>);
  static_assert(std::same_as<decltype(ex::get_completion_domain<set_error_t>(throwing, env)),
                             ex::indeterminate_domain<Value, Error>>);
  return true;
}

int main(int, char**) {
  static_assert(test_customization<ex::bulk_t>());
  static_assert(test_customization<ex::bulk_chunked_t>());
  static_assert(test_child_category());
  static_assert(test_attributes(ex::bulk));
  static_assert(test_attributes(ex::bulk_chunked));
  static_assert(test_attributes(ex::bulk_unchunked));
  return 0;
}
