//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.snd.expos] Validate every child before computing per-tag completion signatures.

#include <execution>
#include <type_traits>

namespace ex = std::execution;

struct Test {};
struct Valid {
  using sender_concept = ex::sender_tag;
  template <class, class...>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t()>{};
  }
};

struct Query : std::forwarding_query_t {};
struct Hidden {};
struct Env {
  int query(Query) const noexcept;
  int query(Hidden) const noexcept;
};

struct Dependent {
  using sender_concept = ex::sender_tag;
  template <class, class E>
    requires ex::__can_query<E, Query> && (!ex::__can_query<E, Hidden>)
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t()>{};
  }
};

template <>
struct ex::__impls_for<Test> : ex::__default_impls {
  template <class, class...>
  static consteval auto __get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t(int)>{};
  }
};

static_assert(ex::sender_in<decltype(ex::__make_sender(Test{}))>);
static_assert(ex::sender<ex::__not_a_sender>);
static_assert(!ex::sender_in<ex::__not_a_sender, Env>);

using Good = ex::__basic_sender<Test, int, Valid, Valid>;
using Bad  = ex::__basic_sender<Test, int, Valid, ex::__not_a_sender>;
using Dep  = ex::__basic_sender<Test, int, Dependent, Valid>;
static_assert(ex::sender_in<Good>);
static_assert(!ex::sender_in<Bad>);
static_assert(!ex::sender_in<Bad, Env>);
static_assert(ex::dependent_sender<Dep>);
static_assert(!ex::sender_in<Dep>);
static_assert(!ex::sender_in<Dep, ex::env<>>);
static_assert(ex::sender_in<Dep, Env>);
static_assert(
    std::is_same_v<ex::completion_signatures_of_t<Dep, Env>, ex::completion_signatures<ex::set_value_t(int)>>);

struct Selective {};

template <>
struct ex::__impls_for<Selective> : ex::__impls_for<Test> {
  template <class S, class...>
    requires(!std::is_lvalue_reference_v<S>)
  static consteval void __check_types() {}
};

using RvalueOnly = ex::__basic_sender<Selective, int>;
static_assert(ex::sender_in<RvalueOnly>);
static_assert(!ex::sender_in<RvalueOnly&>);

static_assert(!ex::__movable_value<int (&)[3]>);
static_assert(ex::__movable_value<int (&)()>);

struct Relay {};

template <>
struct ex::__impls_for<Relay> : ex::__default_impls {
  template <class S, class... E>
  static consteval auto __get_completion_signatures() {
    return ex::get_completion_signatures<ex::__child_type<S>, ex::__fwd_env_t<E>...>();
  }
};

// The child supports env<> but cannot describe its completions without an environment.
struct NeedsEnv {
  using sender_concept = ex::sender_tag;
  template <class, class E>
  static consteval auto get_completion_signatures() {
    if constexpr (ex::__can_query<E, Query>)
      return ex::completion_signatures<ex::set_stopped_t()>{};
    else
      return ex::completion_signatures<ex::set_value_t()>{};
  }
};

using Wrapped = decltype(ex::__make_sender(Relay{}, 0, NeedsEnv{}));
static_assert(ex::dependent_sender<Wrapped>);
static_assert(!ex::sender_in<Wrapped>);
static_assert(!ex::sends_stopped<Wrapped, ex::env<>>);
static_assert(ex::sends_stopped<Wrapped, Env>);
