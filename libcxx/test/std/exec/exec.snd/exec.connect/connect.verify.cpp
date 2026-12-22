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

// [exec.connect]

#include <execution>

namespace ex = std::execution;

struct Receiver {
  using receiver_concept = ex::receiver_tag;
};

struct MoveOnly : Receiver {
  MoveOnly(MoveOnly&&) = default;
  void set_value(int) && noexcept;
};

struct Operation {
  using operation_state_concept = ex::operation_state_tag;
  void start() & noexcept;
};

struct NoSignatures {
  using sender_concept = ex::sender_tag;
  Operation connect(auto&&);
};

struct Sender : NoSignatures {
  template <class, class...>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t(int)>{};
  }
};

struct BadOperation : Sender {
  int connect(MoveOnly);
};

// The mandates apply even in unevaluated calls.
using BadSender   = ex::connect_result_t<NoSignatures, Receiver>; // expected-error@*:* {{sender_in}}
using BadReceiver = ex::connect_result_t<Sender, Receiver>;       // expected-error@*:* {{receiver-of}}
// expected-error@*:* 0-1 {{call to implicitly-deleted copy constructor}}
using BadLvalue = ex::connect_result_t<Sender, MoveOnly&>;      // expected-error@*:* {{receiver-of}}
using BadResult = ex::connect_result_t<BadOperation, MoveOnly>; // expected-error@*:* {{operation_state}}
