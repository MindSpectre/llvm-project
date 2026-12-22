//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.just] just, just_error, just_stopped

#include <cassert>
#include <execution>
#include <memory>
#include <type_traits>
#include <utility>

namespace ex = std::execution;

static_assert(std::is_same_v<decltype(ex::just), const ex::just_t>);
static_assert(std::is_same_v<decltype(ex::just_error), const ex::just_error_t>);
static_assert(std::is_same_v<decltype(ex::just_stopped), const ex::just_stopped_t>);

struct Immovable {
  Immovable(Immovable&&) = delete;
};

using MoveOnly = std::unique_ptr<int>;
static_assert(!std::is_invocable_v<ex::just_t, int, Immovable>);
static_assert(!std::is_invocable_v<ex::just_t, int (&)[3]>);
static_assert(!std::is_invocable_v<ex::just_t, MoveOnly&>);
static_assert(!std::is_invocable_v<ex::just_error_t>);
static_assert(!std::is_invocable_v<ex::just_error_t, int, int>);
static_assert(!std::is_invocable_v<ex::just_error_t, Immovable>);
static_assert(!std::is_invocable_v<ex::just_error_t, const char (&)[2]>);
static_assert(!std::is_invocable_v<ex::just_error_t, const MoveOnly&>);
static_assert(!std::is_invocable_v<ex::just_stopped_t, int>);

struct Scheduler {
  using scheduler_concept = ex::scheduler_tag;
  int id;
  constexpr auto schedule() const noexcept { return ex::just(); }
  constexpr ex::forward_progress_guarantee query(ex::get_forward_progress_guarantee_t) const noexcept {
    return ex::forward_progress_guarantee::weakly_parallel;
  }
  bool operator==(const Scheduler&) const = default;
};

struct Domain {};
struct Env {
  int id;
  constexpr Scheduler query(ex::get_scheduler_t) const noexcept { return Scheduler{id}; }
  constexpr Domain query(ex::get_domain_t) const noexcept { return {}; }
};

template <class Tag, class... Args, class Sender>
constexpr void check_sender(const Sender& sender) {
  using Sigs = ex::completion_signatures<Tag(Args...)>;
  static_assert(std::is_same_v<ex::completion_signatures_of_t<Sender>, Sigs>);
  static_assert(std::is_same_v<ex::completion_signatures_of_t<Sender, Env>, Sigs>);

  auto attrs = ex::get_env(sender);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<Tag>(attrs, Env{})), Domain>);
  static_assert(std::is_same_v<decltype(ex::get_completion_domain<Tag>(attrs, ex::env<>{})), ex::default_domain>);
  static_assert(!std::is_invocable_v<ex::get_completion_scheduler_t<Tag>, decltype(attrs), ex::env<>>);
  assert(ex::get_completion_scheduler<Tag>(attrs, Env{42}) == Scheduler{42});

  auto check_tag = [&]<class Other>(Other) {
    constexpr bool selected = std::is_same_v<Tag, Other>;
    static_assert(std::is_invocable_v<ex::get_completion_domain_t<Other>, decltype(attrs), Env> == selected);
    static_assert(std::is_invocable_v<ex::get_completion_scheduler_t<Other>, decltype(attrs), Env> == selected);
  };
  check_tag(ex::set_value);
  check_tag(ex::set_error);
  check_tag(ex::set_stopped);
}

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& result;

  constexpr void set_value() && noexcept { ++result; }
  constexpr void set_value(int&& first, long&& second) && noexcept {
    result += first + static_cast<int>(second);
    first = 0;
  }
  constexpr void set_value(MoveOnly value) && noexcept { result += *value; }
  constexpr void set_error(int&& error) && noexcept { result -= error; }
  constexpr void set_error(MoveOnly error) && noexcept { result -= *error; }
  constexpr void set_stopped() && noexcept { --result; }
};

template <class Sender>
constexpr void check_start(Sender&& sender, int expected) {
  int result = 0;
  auto op    = ex::connect(std::forward<Sender>(sender), Receiver{result});
  assert(result == 0);
  ex::start(op);
  assert(result == expected);
}

struct ExplicitCopy {
  int value;
  constexpr explicit ExplicitCopy(int n) : value(n) {}
  constexpr explicit ExplicitCopy(const ExplicitCopy&) = default;
  constexpr ExplicitCopy(ExplicitCopy&&)               = default;
};

struct DestroyingReceiver {
  using receiver_concept = ex::receiver_tag;
  void*& operation;
  void (*destroy)(void*);

  constexpr void set_value(ExplicitCopy&& data) && noexcept {
    assert(data.value == 55);
    destroy(std::exchange(operation, nullptr));
  }
};

constexpr void test_destroy_in_completion() {
  ExplicitCopy data(55);
  auto sender     = ex::just(data);
  data.value      = 0;
  using Operation = ex::connect_result_t<decltype(sender), DestroyingReceiver>;
  void* op        = nullptr;
  auto destroy    = [](void* ptr) { delete static_cast<Operation*>(ptr); };
  op              = new Operation(ex::connect(std::move(sender), DestroyingReceiver{op, destroy}));
  ex::start(*static_cast<Operation*>(op));
  assert(op == nullptr);
}

constexpr int function() { return 0; }

constexpr bool test() {
  static_assert(std::is_same_v<ex::tag_of_t<decltype(ex::just())>, ex::just_t>);
  static_assert(std::is_same_v<ex::tag_of_t<decltype(ex::just_error(1))>, ex::just_error_t>);
  static_assert(std::is_same_v<ex::tag_of_t<decltype(ex::just_stopped())>, ex::just_stopped_t>);

  check_sender<ex::set_value_t>(ex::just());
  check_start(ex::just(), 1);
  check_sender<ex::set_value_t, int (*)()>(ex::just(function));

  int i        = 3;
  const long j = 5;
  auto values  = ex::just(i, j);
  auto error   = ex::just_error(std::as_const(i));
  i            = 7;
  check_sender<ex::set_value_t, int, long>(values);
  check_sender<ex::set_error_t, int>(error);
  check_start(values, 8);
  check_start(std::as_const(values), 8);
  check_start(error, -3);
  check_start(std::as_const(error), -3);

  auto single = ex::just(std::make_unique<int>(23));
  static_assert(!ex::sender<decltype(single)&>);
  check_sender<ex::set_value_t, MoveOnly>(single);
  check_start(std::move(single), 23);
  check_start(ex::just_error(std::make_unique<int>(17)), -17);

  check_sender<ex::set_stopped_t>(ex::just_stopped());
  check_start(ex::just_stopped(), -1);

  test_destroy_in_completion();
  return true;
}

int main(int, char**) {
  static_assert(test());
  test();
  return 0;
}
