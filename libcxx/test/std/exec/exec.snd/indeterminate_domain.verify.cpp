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

// [exec.domain.indeterminate] mandates

#include <execution>

namespace ex = std::execution;

struct Sender {
  using sender_concept = ex::sender_tag;
};

struct Other : Sender {};

struct Domain {
  Other transform_sender(ex::start_t, Sender, const int&) const;
};

void test() {
  using D = ex::indeterminate_domain<ex::default_domain, Domain>;
  D::transform_sender(
      ex::start, Sender{}, 0); // expected-error@*:* {{indeterminate_domain requires the same decayed sender type}}
}
