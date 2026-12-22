//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads
// REQUIRES: std-at-least-c++26

// [exec.when.all] when_all_with_variant

#include <cassert>
#include <concepts>
#include <execution>
#include <memory>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

namespace ex = std::execution;
using ex::set_error_t;
using ex::set_stopped_t;
using ex::set_value_t;

using Adaptor  = ex::when_all_with_variant_t;
using MoveOnly = decltype(ex::just(std::make_unique<int>()));
static_assert(!std::invocable<Adaptor>);
static_assert(!std::invocable<Adaptor, int, MoveOnly>);
static_assert(!std::invocable<Adaptor, MoveOnly&>);
static_assert(std::invocable<Adaptor, MoveOnly>);

template <class S>
concept CanTransform =
    requires(S&& s) { ex::when_all_with_variant.transform_sender(ex::set_value, std::forward<S>(s), ex::env<>{}); };
static_assert(!CanTransform<decltype(ex::when_all(ex::just()))>);

struct Choice {
  using sender_concept = ex::sender_tag;
  int value;

  template <class Self>
  static consteval auto get_completion_signatures() {
    if constexpr (std::is_lvalue_reference_v<Self>)
      return ex::completion_signatures<set_value_t(long)>{};
    else
      return ex::completion_signatures<set_value_t(int&), set_value_t(int, char)>{};
  }

  template <class R>
  struct Operation {
    using operation_state_concept = ex::operation_state_tag;
    R rcvr;
    int value;

    void start() & noexcept {
      if (value < 0)
        ex::set_value(std::move(rcvr), value);
      else
        ex::set_value(std::move(rcvr), std::move(value), 'x');
    }
  };

  template <class R>
  auto connect(R rcvr) && noexcept {
    return Operation<R>{std::move(rcvr), value};
  }
};

using Values = std::variant<std::tuple<int>, std::tuple<int, char>>;
using Empty  = std::variant<std::tuple<>>;

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& calls;

  void set_value(Values a, Empty, Values b) && noexcept {
    assert(std::get<0>(a) == std::tuple(-1));
    assert(std::get<1>(b) == std::tuple(42, 'x'));
    ++calls;
  }
};

void test_values() {
  Choice child{-1};
  const auto sender = ex::when_all_with_variant(child, ex::just(), Choice{42});
  child.value       = 1;
  using S           = decltype((sender));
  static_assert(std::same_as<ex::tag_of_t<S>, Adaptor>);
  static_assert(CanTransform<S>);
  static_assert(std::same_as<ex::tag_of_t<decltype(ex::transform_sender(sender, ex::env<>{}))>, ex::when_all_t>);
  using Expected = ex::completion_signatures<set_value_t(Values, Empty, Values)>;
  static_assert(std::same_as<ex::completion_signatures_of_t<S>, Expected>);
  static_assert(std::same_as<ex::completion_signatures_of_t<S, ex::env<>>, Expected>);
  int calls = 0;
  auto op   = ex::connect(sender, Receiver{calls});
  assert(calls == 0);
  ex::start(op);
  assert(calls == 1);
}

struct Domain {
  template <ex::sender S>
    requires std::same_as<ex::tag_of_t<S>, Adaptor>
  static auto transform_sender(set_value_t, S&& s, const auto&) {
    auto&& [tag, data, child] = s;
    static_assert(std::same_as<ex::tag_of_t<decltype(child)>, ex::just_t>);
    return ex::into_variant(std::forward_like<S>(child));
  }
};

struct DomainReceiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  auto get_env() const noexcept { return ex::prop{ex::get_domain, Domain{}}; }
  void set_value(std::variant<std::tuple<int>> value) && noexcept { result = std::get<0>(std::get<0>(value)); }
};

void test_domain() {
  auto sender = ex::when_all_with_variant(ex::just(99));
  int result  = 0;
  DomainReceiver r{result};
  auto attrs = ex::get_env(sender);
  static_assert(std::same_as<decltype(ex::get_completion_domain<set_value_t>(attrs, r.get_env())), Domain>);
  static_assert(!std::invocable<ex::get_completion_domain_t<set_error_t>, decltype(attrs), ex::env<>>);
  using Transformed = decltype(ex::transform_sender(sender, r.get_env()));
  static_assert(std::same_as<ex::tag_of_t<Transformed>, ex::into_variant_t>);
  auto op = ex::connect(sender, r);
  ex::start(op);
  assert(result == 99);
}

using Pointer = std::variant<std::tuple<std::unique_ptr<int>>>;
struct AsyncReceiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  void set_value(Pointer a, Empty) && noexcept { result = *std::get<0>(std::get<0>(a)); }
  void set_stopped() && noexcept { assert(false); }
};

void test_async() {
  ex::run_loop loop;
  auto sch    = loop.get_scheduler();
  auto sender = ex::when_all_with_variant(ex::continues_on(ex::just(std::make_unique<int>(42)), sch), ex::just());
  using S     = decltype(sender);
  static_assert(!CanTransform<S&>);
  static_assert(std::same_as<ex::completion_signatures_of_t<S>,
                             ex::completion_signatures<set_value_t(Pointer, Empty), set_stopped_t()>>);
  auto attrs = ex::get_env(sender);
  static_assert(!std::invocable<ex::get_completion_scheduler_t<set_value_t>, decltype(attrs), ex::env<>>);
  int result = 0;
  auto op    = ex::connect(std::move(sender), AsyncReceiver{result});
  ex::start(op);
  assert(result == 0);
  loop.finish();
  loop.run();
  assert(result == 42);
}

struct FailureReceiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  void set_error(int err) && noexcept { result = err; }
  void set_stopped() && noexcept { result = -1; }
};

template <class S>
void test_cancel(S failure, int expected) {
  ex::run_loop loop;
  bool ran    = false;
  auto task   = ex::schedule(loop.get_scheduler()) | ex::then([&]() noexcept { ran = true; });
  auto sender = ex::when_all_with_variant(failure, task);
  auto attrs  = ex::get_env(sender);
  using Tag   = std::conditional_t<std::same_as<S, decltype(ex::just_stopped())>, set_stopped_t, set_error_t>;
  assert(ex::get_completion_scheduler<Tag>(attrs, ex::env<>{}) == loop.get_scheduler());
  int result = 0;
  auto op    = ex::connect(std::move(sender), FailureReceiver{result});
  ex::start(op);
  assert(result == 0);
  loop.finish();
  loop.run();
  assert(!ran);
  assert(result == expected);
}

struct Query : std::forwarding_query_t {
  template <class Env>
  auto operator()(const Env& env) const noexcept -> decltype(env.query(*this)) {
    return env.query(*this);
  }
};
using Read = decltype(ex::when_all_with_variant(ex::read_env(Query{})));
static_assert(ex::dependent_sender<Read>);
static_assert(!ex::sender_in<Read, ex::env<>>);
static_assert(!ex::sender_in<Read, ex::prop<Query, std::unique_ptr<int>>>);
static_assert(std::same_as<ex::completion_signatures_of_t<Read, ex::prop<Query, int>>,
                           ex::completion_signatures<set_value_t(std::variant<std::tuple<int>>)>>);

int main(int, char**) {
  test_values();
  test_domain();
  test_async();
  test_cancel(ex::just_error(7), 7);
  test_cancel(ex::just_stopped(), -1);
  return 0;
}
