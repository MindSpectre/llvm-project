// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_READ_ENV_H
#define _LIBCPP___EXECUTION_READ_ENV_H

#include <__concepts/same_as.h>
#include <__config>
#include <__exception/exception_ptr.h>
#include <__execution/basic_sender.h>
#include <__execution/completion_functions.h>
#include <__execution/env.h>
#include <__execution/queries.h>
#include <__execution/scheduler_queries.h>
#include <__execution/sender.h>
#include <__execution/sender_env.h>
#include <__execution/try_eval.h>
#include <__type_traits/decay.h>
#include <__type_traits/is_void.h>
#include <__utility/declval.h>
#include <__utility/forward.h>
#include <__utility/move.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.read.env]
template <class _Tp>
concept __non_void = !is_void_v<_Tp>;

// CHECK-TYPES tests an lvalue environment. The actual query is called on
// get_env's result, which can also be a prvalue or an xvalue.
template <class _Env>
_Env __read_env_arg() noexcept;

template <class _Query, class _Env>
concept __readable_env = requires(_Query& __query, _Env& __env) {
  { _Query()(__env) } -> __non_void;
  __query(execution::__read_env_arg<_Env>());
};

template <class _Query, class _Env>
concept __throwing_read_env =
    __readable_env<_Query, _Env> && (!noexcept(std::declval<_Query&>()(execution::__read_env_arg<_Env>())));

template <class _Query>
struct __read_env_attrs : __inline_attrs<set_value_t> {
  using __inline_attrs<set_value_t>::query;

  template <class _Tag, class...>
  static constexpr bool __is_inline = same_as<_Tag, set_value_t> || same_as<_Tag, set_error_t>;

  template <class _Env>
    requires __throwing_read_env<_Query, _Env>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto
  query(get_completion_scheduler_t<set_error_t>, _Env&& __env) noexcept(noexcept(execution::get_scheduler(__env)))
      -> decltype(execution::get_scheduler(__env)) {
    return execution::get_scheduler(__env);
  }

  template <class _Env>
    requires __throwing_read_env<_Query, _Env>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto query(get_completion_domain_t<set_error_t>, _Env&& __env) noexcept {
    return execution::get_domain(__env);
  }
};

struct __read_env;

template <>
struct __impls_for<__read_env> : __default_impls {
  static constexpr auto __get_attrs = []<class _Query>(const _Query&) noexcept { return __read_env_attrs<_Query>{}; };

  static constexpr auto __start = [](auto __query, auto& __rcvr) noexcept {
    // The result can refer to a subobject of a temporary environment.
    execution::__try_eval(__rcvr, [&]() noexcept(noexcept(__query(execution::get_env(__rcvr)))) {
      if constexpr (is_void_v<decltype(__query(execution::get_env(__rcvr)))>)
        (__query(execution::get_env(__rcvr)), execution::set_value(std::move(__rcvr)));
      else
        execution::set_value(std::move(__rcvr), __query(execution::get_env(__rcvr)));
    });
  };

  template <class _Sndr, class _Env, class _Query = decay_t<__data_type<_Sndr>>>
    requires __readable_env<_Query, _Env>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __get_completion_signatures() {
    using _Result = decltype(std::declval<_Query&>()(execution::__read_env_arg<_Env>()));
    if constexpr (__throwing_read_env<_Query, _Env>)
      return execution::__set_value_signatures<_Result, set_error_t(exception_ptr)>();
    else
      return execution::__set_value_signatures<_Result>();
  }
};

struct __read_env {
  template <__movable_value _Query>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Query&& __query) {
    return execution::__make_sender(__read_env{}, std::forward<_Query>(__query));
  }
};

inline constexpr __read_env read_env{};

#  if _LIBCPP_HAS_THREADS
template <>
struct __signature_query<__basic_sender<__read_env, get_stop_token_t>> {
  using type                          = get_stop_token_t;
  static constexpr bool __fixed_agent = false;
};
#  endif

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_READ_ENV_H
