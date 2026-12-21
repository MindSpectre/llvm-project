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

// [exec.recv.concepts]

#include <execution>

namespace ex = std::execution;

// Checking the concepts instantiates the mandates of get_env and set_value.
struct BadEnvironment {
  using receiver_concept = ex::receiver_tag;
  void get_env() const noexcept;
};

struct BadCompletion {
  using receiver_concept = ex::receiver_tag;
  void set_value() &&;
};

// expected-error@*:* {{get_env must return a queryable type}}
constexpr bool bad_environment = ex::receiver<BadEnvironment>;
// expected-error@*:* {{set_value must be noexcept}}
constexpr bool bad_completion = ex::__receiver_of<BadCompletion, ex::completion_signatures<ex::set_value_t()>>;
