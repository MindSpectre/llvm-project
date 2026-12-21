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
#include <concepts>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

namespace ex = std::execution;

using Value = ex::set_value_t;
using Error = ex::set_error_t;
using Stop  = ex::set_stopped_t;
using Env   = ex::env<>;

template <class... Sigs>
struct Sender {
  using sender_concept = ex::sender_tag;

  template <class Self, class E>
  static consteval ex::completion_signatures<Sigs...> get_completion_signatures() {
    return {};
  }
};

template <class A, class B>
using Pair = std::pair<A, B>;

using Fixed = Sender<Error(int&), Value(int, long&), Stop(), Value(float, short), Error(int&&)>;
static_assert(std::same_as<ex::value_types_of_t<Fixed, Env, Pair, Pair>, Pair<Pair<int, long&>, Pair<float, short>>>);
static_assert(std::same_as<ex::error_types_of_t<Fixed, Env, Pair>, Pair<int&, int&&>>);
static_assert(ex::sends_stopped<Fixed>);

using Duplicates =
    Sender<Value(int&), Value(), Error(long), Value(const int&), Error(const long&), Value(), Error(int)>;
static_assert(std::same_as<ex::value_types_of_t<Duplicates>, std::variant<std::tuple<int>, std::tuple<>>>);
static_assert(std::same_as<ex::error_types_of_t<Duplicates>, std::variant<long, int>>);
static_assert(!ex::sends_stopped<Duplicates>);

using Empty = ex::value_types_of_t<Sender<>>;
static_assert(std::same_as<ex::error_types_of_t<Sender<Value()>>, Empty>);
static_assert(!std::is_default_constructible_v<Empty>);
static_assert(!ex::sends_stopped<Sender<>>);
static_assert(std::same_as<ex::value_types_of_t<Sender<Stop()>, Env, std::tuple, std::tuple>, std::tuple<>>);

template <class S>
concept HasValues = requires { typename ex::value_types_of_t<S>; };
template <class S>
concept HasErrors = requires { typename ex::error_types_of_t<S>; };
template <class S>
concept HasStopped = requires { ex::sends_stopped<S>; };

static_assert(!HasValues<int>);
static_assert(!HasErrors<int>);
static_assert(!HasStopped<int>);
