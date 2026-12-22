//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads, no-exceptions
// REQUIRES: std-at-least-c++26

// [exec.sync.wait] A throw while initializing make_exception_ptr's argument
// escapes the noexcept set_error member.

#include <cstdlib>
#include <exception>
#include <execution>
#include <utility>

namespace ex = std::execution;

struct ThrowOnCopy {
  ThrowOnCopy() = default;
  ThrowOnCopy(const ThrowOnCopy&) {
    std::set_terminate([] { std::_Exit(0); });
    throw 42;
  }
};

struct Sender {
  using sender_concept = ex::sender_tag;

  template <class, class>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t(), ex::set_error_t(const ThrowOnCopy&)>{};
  }

  template <class R>
  struct Operation {
    using operation_state_concept = ex::operation_state_tag;
    R rcvr;

    void start() & noexcept {
      const ThrowOnCopy error;
      ex::set_error(std::move(rcvr), error);
    }
  };

  template <class R>
  auto connect(R rcvr) && noexcept {
    return Operation<R>{std::move(rcvr)};
  }
};

int main(int, char**) {
  try {
    (void)std::this_thread::sync_wait(Sender{});
  } catch (...) {
    // An exception rethrown to the caller must not trigger our terminate handler.
    return 1;
  }
  return 1;
}
