//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads
// REQUIRES: std-at-least-c++26

// [exec.sync.wait.var] this_thread::sync_wait_with_variant mandates

#include <execution>
#include <memory>
#include <optional>
#include <tuple>

namespace ex = std::execution;
using std::this_thread::sync_wait_with_variant;

struct NoSignatures {
  using sender_concept = ex::sender_tag;
};

struct InvalidValue : NoSignatures {
  template <class, class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t(std::unique_ptr<int>&)>{};
  }
};

struct Domain {
  static std::optional<std::tuple<int>> apply_sender(std::this_thread::sync_wait_with_variant_t, auto);
};

struct WrongResult : NoSignatures {
  template <class, class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t(int)>{};
  }

  auto get_env() const noexcept { return ex::prop{ex::get_completion_domain<ex::set_value_t>, Domain{}}; }
};

using Invalid = decltype(sync_wait_with_variant(NoSignatures{})); // expected-error@*:* {{requires sender_in}}
using Value   = decltype(sync_wait_with_variant(InvalidValue{})); // expected-error@*:* {{requires sender_in}}
using Wrong   = decltype(sync_wait_with_variant(WrongResult{}));  // expected-error@*:* {{apply_sender must return}}

// into_variant preserves the absence of a value signature, so the default sync_wait cannot be used.
using Zero = decltype(sync_wait_with_variant(
    ex::just_stopped())); // expected-error@*:* {{exactly one value completion signature}}
