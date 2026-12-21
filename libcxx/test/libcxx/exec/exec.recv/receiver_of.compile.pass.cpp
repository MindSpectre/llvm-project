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

using Value   = ex::set_value_t;
using Error   = ex::set_error_t;
using Stopped = ex::set_stopped_t;

struct Receiver {
  using receiver_concept = ex::receiver_tag;
  void set_value(int&, long&&) && noexcept;
  void set_error(int) && noexcept;
  void set_stopped() && noexcept;
};

struct ValueOnly {
  using receiver_concept = ex::receiver_tag;
  void set_value(int&, long&&) && noexcept;
};

using Empty = ex::completion_signatures<>;
using Sigs  = ex::completion_signatures<Value(int&, long), Error(int), Stopped()>;
struct Derived : Sigs {};

static_assert(ex::__receiver_of<Receiver, Empty>);
static_assert(!ex::__receiver_of<int, Empty>);
static_assert(ex::__receiver_of<Receiver, Sigs>);
// The receiver is always completed as a non-const rvalue.
static_assert(ex::__receiver_of<const Receiver&, Sigs>);
static_assert(ex::__receiver_of<Receiver, Derived>);
static_assert(!ex::__receiver_of<Receiver, const Sigs>);
static_assert(!ex::__receiver_of<Receiver, Sigs&>);
static_assert(!ex::__receiver_of<Receiver, int>);

static_assert(ex::__receiver_of<ValueOnly, ex::completion_signatures<Value(int&, long&&)>>);
static_assert(!ex::__receiver_of<ValueOnly, Sigs>);
static_assert(!ex::__receiver_of<ValueOnly, ex::completion_signatures<Stopped()>>);
static_assert(!ex::__receiver_of<Receiver, ex::completion_signatures<Value(int, long)>>);
static_assert(!ex::__receiver_of<Receiver, ex::completion_signatures<Value(int&, long&)>>);
static_assert(!ex::__receiver_of<Receiver, ex::completion_signatures<Error(int*)>>);
