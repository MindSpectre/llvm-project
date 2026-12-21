//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// UNSUPPORTED: libcpp-has-no-experimental-execution, no-threads
// REQUIRES: std-at-least-c++26

// [exec.run.loop.general] Scheduling uses an intrusive queue of operation states.

#include <cassert>
#include <execution>
#include <type_traits>

#include "count_new.h"

namespace ex = std::execution;

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  int& count;
  void set_value() && noexcept { ++count; }
};

int main(int, char**) {
  ex::run_loop loop;
  DisableAllocationGuard guard;
  auto sndr   = ex::schedule(loop.get_scheduler());
  int count   = 0;
  auto first  = ex::connect(sndr, Receiver{count});
  auto second = ex::connect(sndr, Receiver{count});
  static_assert(!std::is_move_constructible_v<decltype(first)>);
  static_assert(!std::is_copy_constructible_v<decltype(first)>);
  ex::start(first);
  ex::start(second);
  loop.finish();
  loop.run();
  assert(count == 2);
  return 0;
}
