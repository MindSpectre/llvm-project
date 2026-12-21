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

// [exec.general], [exec.cmplsig]

#include <concepts>
#include <execution>
#include <type_traits>

namespace ex  = std::execution;
using Value   = ex::set_value_t;
using Error   = ex::set_error_t;
using Stopped = ex::set_stopped_t;
using Empty   = ex::completion_signatures<>;
using Sigs = ex::completion_signatures<Value(int&), Error(long), Value(), Stopped(), Value(int&), Value(int, char&&)>;

static_assert(ex::__valid_completion_signatures<Sigs>);
static_assert(!ex::__valid_completion_signatures<const Sigs>);
static_assert(!ex::__valid_completion_signatures<Sigs&>);
static_assert(!ex::__valid_completion_signatures<void>);

static_assert(ex::__matching_sig<Value(int, float&), Value(int&&, float&)>);
static_assert(!ex::__matching_sig<Value(int), Value(int&)>);
static_assert(!ex::__matching_sig<Value(int), Value(const int&&)>);
static_assert(!ex::__matching_sig<Value(int), Error(int)>);
static_assert(!ex::__matching_sig<Value(int), Value()>);

static_assert(Empty::__count_of(ex::set_value) == 0);
static_assert(Sigs::__count_of(ex::set_value) == 4);
static_assert(Sigs::__count_of(ex::set_error) == 1);
static_assert(Sigs::__count_of(ex::set_stopped) == 1);
static_assert(Sigs::__count_of(0) == 0);

static_assert([] {
  int result = 0;
  auto visit = [&]<class Tag, class... Args>(Tag (*fn)(Args...)) {
    if (fn != nullptr)
      result = -1;
    result = result * 10 + sizeof...(Args);
  };
  Empty::__for_each(visit);
  Sigs::__for_each(visit);
  return result == 110012;
}());

template <class...>
struct List;

template <class T, class U>
using Pair = List<T, U>;

template <class T>
using One = ex::__gather_signatures<Value, T, std::decay_t, std::type_identity_t>;

template <class T>
concept HasOne = requires { typename One<T>; };

using Single = ex::completion_signatures<Stopped(), Value(const int&), Error(int)>;
static_assert(std::same_as<One<Single>, int>);
static_assert(!HasOne<Empty>);
static_assert(!HasOne<ex::completion_signatures<Value()>>);
static_assert(!HasOne<ex::completion_signatures<Value(int, long)>>);
static_assert(!HasOne<ex::completion_signatures<Value(int), Value(long)>>);
static_assert(!HasOne<int>);

using Both = ex::completion_signatures<Value(int, char&&), Error(long), Value(float&, double)>;
static_assert(
    std::same_as<ex::__gather_signatures<Value, Both, Pair, Pair>, Pair<Pair<int, char&&>, Pair<float&, double>>>);
static_assert(std::same_as<ex::__gather_signatures<Value, Empty, Pair, List>, List<>>);
static_assert(std::same_as<ex::__gather_signatures<Stopped, Single, List, List>, List<List<>>>);
static_assert(std::same_as<ex::__gather_signatures<Error, Sigs, std::type_identity_t, List>, List<long>>);
static_assert(std::same_as<ex::__gather_signatures<Value, Sigs, List, List>,
                           List<List<int&>, List<>, List<int&>, List<int, char&&>>>);
