//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.snd.concepts]

#include <execution>

namespace ex = std::execution;

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  Receiver(Receiver&&)   = default;
  void set_value() && noexcept;
};

struct Operation {
  using operation_state_concept = ex::operation_state_tag;
  void start() & noexcept;
};

struct NoConnect {
  using sender_concept = ex::sender_tag;
  template <class, class...>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t()>{};
  }
};

struct Sender : NoConnect {
  Operation connect(auto&&) &&;
};

static_assert(ex::__sender_to<Sender, Receiver>);
static_assert(!ex::__sender_to<Sender&, Receiver>);
static_assert(!ex::__sender_to<Sender, Receiver&>);
static_assert(!ex::__sender_to<NoConnect, Receiver>);
static_assert(!ex::__sender_to<Sender, int>);
static_assert(!ex::__sender_to<int, Receiver>);
