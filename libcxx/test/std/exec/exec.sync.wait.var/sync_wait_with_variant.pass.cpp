//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads
// REQUIRES: std-at-least-c++26

// [exec.sync.wait.var] this_thread::sync_wait_with_variant

#include <cassert>
#include <execution>
#include <memory>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

#include "test_macros.h"

namespace ex = std::execution;
using std::this_thread::sync_wait_with_variant;
using std::this_thread::sync_wait_with_variant_t;

static_assert(std::is_same_v<decltype(sync_wait_with_variant), const sync_wait_with_variant_t>);
static_assert(!std::is_invocable_v<sync_wait_with_variant_t, int>);

enum class Path { ref, const_ref, pair, stopped, error };

struct Choice {
  using sender_concept = ex::sender_tag;
  Path path;

  template <class Self, class>
  static consteval auto get_completion_signatures() {
    if constexpr (std::is_lvalue_reference_v<Self>)
      return ex::completion_signatures<ex::set_value_t(long)>{};
    else
      return ex::completion_signatures<ex::set_value_t(int&),
                                       ex::set_value_t(const int&),
                                       ex::set_value_t(bool, long),
                                       ex::set_stopped_t(),
                                       ex::set_error_t(int)>{};
  }

  template <class R>
  struct Operation {
    using operation_state_concept = ex::operation_state_tag;
    R rcvr;
    Path path;
    int data = 42;

    void start() & noexcept {
      switch (path) {
      case Path::ref:
        return ex::set_value(std::move(rcvr), data);
      case Path::const_ref:
        return ex::set_value(std::move(rcvr), std::as_const(data));
      case Path::pair:
        return ex::set_value(std::move(rcvr), true, 17L);
      case Path::stopped:
        return ex::set_stopped(std::move(rcvr));
      case Path::error:
        return ex::set_error(std::move(rcvr), 23);
      }
    }
  };

  template <class R>
  auto connect(R rcvr) && {
    return Operation<R>{std::move(rcvr), path};
  }
};

using Values = std::variant<std::tuple<int>, std::tuple<bool, long>>;

struct Custom;
struct CustomStopped;

struct Domain {
  static auto apply_sender(sync_wait_with_variant_t, CustomStopped&&);
  static std::optional<Values> apply_sender(sync_wait_with_variant_t, Custom&) { return Values(std::tuple(1)); }
  static std::optional<Values> apply_sender(sync_wait_with_variant_t, Custom&&) {
    return Values(std::tuple(false, 2L));
  }
};

// No connect member. The domain handles the original sender directly.
struct Custom {
  using sender_concept = ex::sender_tag;

  template <class, class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t(int), ex::set_value_t(bool, long)>{};
  }

  struct Attrs {
    template <class Env>
      requires requires(const Env& env) { ex::get_delegation_scheduler(env); }
    Domain query(ex::get_completion_domain_t<ex::set_value_t>, const Env&) const noexcept;
  };

  Attrs get_env() const noexcept;
};

// Only the default implementation calls sync_wait and needs a value signature.
struct CustomStopped : Custom {
  template <class, class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_stopped_t()>{};
  }
};

auto Domain::apply_sender(sync_wait_with_variant_t, CustomStopped&&) {
  return std::optional<ex::value_types_of_t<CustomStopped>>{};
}

int main(int, char**) {
  auto empty = sync_wait_with_variant(ex::just());
  static_assert(std::is_same_v<decltype(empty), std::optional<std::variant<std::tuple<>>>>);
  assert(empty && empty->index() == 0);

  auto ref = sync_wait_with_variant(Choice{Path::ref});
  static_assert(std::is_same_v<decltype(ref), std::optional<Values>>);
  assert(ref && std::get<0>(*ref) == std::tuple(42));
  assert(sync_wait_with_variant(Choice{Path::const_ref}) == ref);

  // into_variant stores a copy of an lvalue and connects it as an rvalue.
  Choice choice{Path::pair};
  static_assert(std::is_same_v<ex::value_types_of_t<Choice&>, std::variant<std::tuple<long>>>);
  auto pair = sync_wait_with_variant(choice);
  static_assert(std::is_same_v<decltype(pair), std::optional<Values>>);
  assert(pair && std::get<1>(*pair) == std::tuple(true, 17L));
  assert(!sync_wait_with_variant(Choice{Path::stopped}));

  auto move_only = sync_wait_with_variant(ex::just(std::make_unique<int>(11)));
  static_assert(std::is_same_v<decltype(move_only), std::optional<std::variant<std::tuple<std::unique_ptr<int>>>>>);
  assert(move_only && *std::get<0>(std::get<0>(*move_only)) == 11);

  auto nested = sync_wait_with_variant(ex::into_variant(Choice{Path::pair}));
  static_assert(std::is_same_v<decltype(nested), std::optional<std::variant<std::tuple<Values>>>>);
  assert(nested && std::get<0>(std::get<0>(*nested)) == *pair);

  assert(!sync_wait_with_variant(CustomStopped{}));
  Custom custom;
  assert(sync_wait_with_variant(custom) == Values(std::tuple(1)));
  assert(sync_wait_with_variant(Custom{}) == Values(std::tuple(false, 2L)));

#ifndef TEST_HAS_NO_EXCEPTIONS
  try {
    (void)sync_wait_with_variant(Choice{Path::error});
    assert(false);
  } catch (int i) {
    assert(i == 23);
  }
#endif
  return 0;
}
