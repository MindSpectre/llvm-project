//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads
// REQUIRES: std-at-least-c++26

// [exec.sync.wait] this_thread::sync_wait mandates

#include <execution>
#include <tuple>

namespace ex = std::execution;
using std::this_thread::sync_wait;

struct NoSignatures {
  using sender_concept = ex::sender_tag;
};

struct Multiple : NoSignatures {
  template <class, class>
  static consteval auto get_completion_signatures() {
    // Distinct signatures still count separately when the decayed tuples match.
    return ex::completion_signatures<ex::set_value_t(int), ex::set_value_t(int&)>{};
  }
};

struct Domain {
  static std::tuple<int> apply_sender(std::this_thread::sync_wait_t, auto);
};

struct WrongResult : NoSignatures {
  template <class, class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t(int)>{};
  }

  auto get_env() const noexcept { return ex::prop{ex::get_completion_domain<ex::set_value_t>, Domain{}}; }
};

using Invalid = decltype(sync_wait(NoSignatures{}));   // expected-error@*:* {{sync_wait requires sender_in}}
using Zero  = decltype(sync_wait(ex::just_stopped())); // expected-error@*:* {{exactly one value completion signature}}
using Two   = decltype(sync_wait(Multiple{}));         // expected-error@*:* {{exactly one value completion signature}}
using Wrong = decltype(sync_wait(WrongResult{}));      // expected-error@*:* {{apply_sender must return}}
