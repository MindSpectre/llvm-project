//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution, gcc, no-threads
// REQUIRES: std-at-least-c++26
// XFAIL: has-no-cxx-module-support

// C++20 modules are incompatible with Clang modules
// ADDITIONAL_COMPILE_FLAGS: -fno-modules
// MODULE_DEPENDENCIES: std

// [exec.starts.on] The empty just sender must connect to an importer's receiver.

import std;
namespace ex = std::execution;
struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& result;
  void set_value(int n) && noexcept { result = n; }
};
int main(int, char**) {
  ex::run_loop loop;
  auto s = ex::starts_on(loop.get_scheduler(), ex::just(42));
  static_assert(std::same_as<ex::tag_of_t<decltype(s)>, ex::starts_on_t>);
  int result = 0;
  auto op    = ex::connect(std::move(s), Receiver{result});
  ex::start(op);
  loop.finish();
  loop.run();
  return result == 42 ? 0 : 1;
}
