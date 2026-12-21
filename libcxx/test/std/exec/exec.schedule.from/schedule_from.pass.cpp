//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.schedule.from] The source domain can customize the transition.

#include <cassert>
#include <execution>
#include <type_traits>
#include <utility>

namespace ex = std::execution;

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& result;

  constexpr void set_value(int& n) && noexcept { ++n; }
  constexpr void set_value(int&& n) && noexcept { result = n; }
  constexpr void set_error(int n) && noexcept { result = -n; }
  constexpr void set_stopped() && noexcept { result = -1; }
};

struct Domain {
  template <class Sender>
    requires std::is_same_v<ex::tag_of_t<Sender>, ex::schedule_from_t>
  static constexpr auto transform_sender(ex::set_value_t, Sender&& sndr, const auto&) noexcept {
    auto& [tag, data, child] = sndr;
    return ex::just(child.value);
  }
};

struct Custom {
  using sender_concept = ex::sender_tag;
  int value;
  constexpr auto get_env() const noexcept { return ex::prop{ex::get_completion_domain<ex::set_value_t>, Domain{}}; }

  template <class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t(int)>{};
  }
};

static_assert(!std::is_invocable_v<ex::schedule_from_t>);
static_assert(!std::is_invocable_v<ex::schedule_from_t, int>);
static_assert(!std::is_invocable_v<ex::schedule_from_t, int, Custom>);

constexpr bool test() {
  int value         = 0;
  auto input        = ex::just() | ex::then([&]() noexcept -> int& { return value; });
  const auto sender = ex::schedule_from(input);
  static_assert(std::is_same_v<ex::tag_of_t<decltype(sender)>, ex::schedule_from_t>);
  static_assert(std::is_same_v<ex::completion_signatures_of_t<decltype(sender)>,
                               ex::completion_signatures<ex::set_value_t(int&)>>);
  auto op = ex::connect(sender, Receiver{value});
  assert(value == 0);
  ex::start(op);
  assert(value == 1);

  auto error = ex::connect(ex::schedule_from(ex::just_error(7)), Receiver{value});
  ex::start(error);
  assert(value == -7);
  auto stopped = ex::connect(ex::schedule_from(ex::just_stopped()), Receiver{value});
  ex::start(stopped);
  assert(value == -1);

  auto custom = ex::connect(ex::schedule_from(Custom{42}), Receiver{value});
  assert(value == -1);
  ex::start(custom);
  assert(value == 42);
  return true;
}

int main(int, char**) {
  static_assert(test());
  test();
  return 0;
}
