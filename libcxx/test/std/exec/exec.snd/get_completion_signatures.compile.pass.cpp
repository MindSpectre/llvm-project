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

// [exec.getcomplsigs], [exec.snd.concepts]

#include <execution>
#include <concepts>
#include <coroutine>
#include <exception>

namespace ex = std::execution;

using Env    = ex::env<>;
using Value  = ex::set_value_t;
using Error  = ex::set_error_t;
using Stop   = ex::set_stopped_t;
using Result = ex::completion_signatures<Value(int)>;
using Extra  = ex::completion_signatures<Value(int), Stop()>;

struct Sender {
  using sender_concept = ex::sender_tag;
};

struct WithoutEnv : Sender {
  template <class Self>
  static consteval Result get_completion_signatures() {
    return {};
  }
};

struct WithEnv : Sender {
  template <class Self>
  static constexpr Extra get_completion_signatures() {
    return {};
  }

  template <class Self, class E>
    requires std::same_as<Self, const WithEnv&> && std::same_as<E, Env>
  static consteval Result get_completion_signatures() {
    return {};
  }
};

struct Dependent : Sender {
  template <class Self, class E>
  static constexpr Result get_completion_signatures() {
    return {};
  }
};

template <class... Args>
concept HasQuery = requires { ex::get_completion_signatures<Args...>(); };

template <class S, class... Envs>
concept HasSignatures = requires { typename ex::completion_signatures_of_t<S, Envs...>; };

static_assert(std::derived_from<ex::dependent_sender_error, std::exception>);
static_assert(std::move_constructible<ex::dependent_sender_error>);
static_assert(ex::sender_in<WithoutEnv>);
static_assert(ex::sender_in<WithoutEnv, Env>);
static_assert(!ex::sender_in<WithoutEnv, void>);
static_assert(!ex::sender_in<WithoutEnv, Env, Env>);
static_assert(!HasQuery<WithoutEnv, Env, Env>);
static_assert(!HasSignatures<WithoutEnv, Env, Env>);
static_assert(!ex::dependent_sender<WithoutEnv>);
static_assert(!ex::dependent_sender<int>);
static_assert(ex::dependent_sender<Dependent>);
static_assert(!HasSignatures<Dependent>);
static_assert(!ex::sender_in<Dependent>);
static_assert(ex::sender_in<Dependent, Env>);
static_assert(std::same_as<ex::completion_signatures_of_t<WithoutEnv, Env>, Result>);
static_assert(std::same_as<ex::completion_signatures_of_t<const WithEnv&>, Extra>);
static_assert(std::same_as<ex::completion_signatures_of_t<const WithEnv&, Env>, Result>);
static_assert(std::same_as<ex::completion_signatures_of_t<WithEnv, Env>, Extra>);
static_assert(std::same_as<decltype(ex::get_completion_signatures<Dependent, Env>()), Result>);

struct Malformed : Sender {
  template <class Self>
  static consteval Result get_completion_signatures() {
    return {};
  }

  template <class Self, class E>
  static constexpr int get_completion_signatures() {
    return 0;
  }
};

struct NonConstant : Sender {
  template <class Self>
  static Result get_completion_signatures() {
    return {};
  }
};

struct InvalidEvaluation : Sender {
  template <class Self>
  static constexpr Result get_completion_signatures() {
    if constexpr (std::same_as<Self, InvalidEvaluation>)
      return NonConstant::get_completion_signatures<Self>();
    return {};
  }
};

struct NestedAlias : Sender {
  using completion_signatures = Result;
};

static_assert(ex::sender_in<Malformed>);
static_assert(!ex::sender_in<Malformed, Env>);
static_assert(!HasSignatures<Malformed, Env>);
static_assert(std::same_as<decltype(ex::get_completion_signatures<Malformed, Env>()), ex::completion_signatures<>>);
static_assert(std::same_as<decltype(ex::get_completion_signatures<NonConstant>()), ex::completion_signatures<>>);
static_assert(!ex::sender_in<NonConstant>);
static_assert(!ex::sender_in<NonConstant, Env>);
static_assert(!ex::sender_in<InvalidEvaluation, Env>);
static_assert(!ex::sender_in<NestedAlias, Env>);

template <class T>
struct Awaiter {
  bool await_ready();
  void await_suspend(std::coroutine_handle<>);
  T await_resume();
};

struct Custom : Awaiter<void> {
  template <class Self>
  static consteval Result get_completion_signatures() {
    return {};
  }
};

struct Adapted {
  template <class Promise>
  Awaiter<long> as_awaitable(Promise&);
};

static_assert(ex::enable_sender<Awaiter<int>>);
static_assert(ex::sender_in<Awaiter<int>>);
static_assert(std::same_as<ex::completion_signatures_of_t<Awaiter<void>>,
                           ex::completion_signatures<Value(), Error(std::exception_ptr), Stop()>>);
static_assert(std::same_as<ex::completion_signatures_of_t<Awaiter<int&>, Env>,
                           ex::completion_signatures<Value(int&), Error(std::exception_ptr), Stop()>>);
static_assert(std::same_as<ex::completion_signatures_of_t<Custom, Env>, Result>);
static_assert(ex::sender<Adapted>);
static_assert(ex::dependent_sender<Adapted>);
static_assert(std::same_as<ex::completion_signatures_of_t<Adapted, Env>,
                           ex::completion_signatures<Value(long), Error(std::exception_ptr), Stop()>>);
