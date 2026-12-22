//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution, gcc
// REQUIRES: std-at-least-c++26
// XFAIL: has-no-cxx-module-support

// C++20 modules are incompatible with Clang modules
// ADDITIONAL_COMPILE_FLAGS: -fno-modules
// MODULE_DEPENDENCIES: std

// [exec.just] Connect a just_stopped sender to a receiver defined by the importer.

import std;

namespace ex = std::execution;

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& completions;
  void set_stopped() && noexcept { ++completions; }
};

int main(int, char**) {
  int completions = 0;
  auto op         = ex::connect(ex::just_stopped(), Receiver{completions});
  if (completions != 0)
    return 1;
  ex::start(op);
  return completions == 1 ? 0 : 1;
}
