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

// [exec.cmplsig]

#include <execution>

namespace ex = std::execution;

template <class... Fns>
concept Valid = requires { typename ex::completion_signatures<Fns...>; };

struct Incomplete;
using Value   = ex::set_value_t;
using Error   = ex::set_error_t;
using Stopped = ex::set_stopped_t;

static_assert(Valid<>);
static_assert(Valid<Value(), Value(int, const float&, int&&), Error(int), Error(Incomplete&), Stopped()>);
static_assert(Valid<Value(Incomplete, void (&)()), Value(Incomplete, void (&)())>);
static_assert(!Valid<Value>);
static_assert(!Valid<void(int)>);
static_assert(!Valid<Value (*)()>);
static_assert(!Valid<Value() noexcept>);
static_assert(!Valid<Value() const>);
static_assert(!Valid<Value(...)>);
static_assert(!Valid<Error()>);
static_assert(!Valid<Error(int, int)>);
static_assert(!Valid<Stopped(int)>);
static_assert(!Valid<Value(int), Error(int), Stopped(int)>);
