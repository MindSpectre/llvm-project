// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_WRITE_ENV_H
#define _LIBCPP___EXECUTION_WRITE_ENV_H

#include <__concepts/same_as.h>
#include <__config>
#include <__execution/basic_sender.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/scheduler_queries.h>
#include <__execution/sender.h>
#include <__execution/sender_adaptor_closure.h>
#include <__execution/sender_env.h>
#include <__type_traits/is_specialization.h>
#include <__type_traits/remove_cvref.h>
#include <__utility/declval.h>
#include <__utility/forward.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.write.env]
// Borrow the data stored in the operation. Construct the forwarding
// environment in place, even when get_env returns an immovable prvalue.
template <class _State, class _Env>
using __written_env = __join_env<const remove_cvref_t<_State>&, __fwd_env_t<_Env>>;

// With no receiver environment, only supply an empty fallback if the
// written state itself answers the child's entire signature dependency.
template <class _State, class _Child>
concept __resolves_signatures =
    __accepts_query<remove_cvref_t<_State>, const typename __signature_query<remove_cvref_t<_Child>>::type&>;

template <class _State, class _Child>
struct __write_env_attrs {
  const _State& __state_;
  __fwd_env_t<env_of_t<_Child>> __attrs_;

  template <class _Query, class... _Args>
    requires(!__is_specialization_v<remove_cvref_t<_Query>, get_completion_scheduler_t>) &&
            (!__is_specialization_v<remove_cvref_t<_Query>, get_completion_domain_t> ||
             same_as<remove_cvref_t<_Query>, get_completion_domain_t<>>) &&
            __accepts_query<decltype(__attrs_), _Query, _Args...>
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) query(_Query&& __query, _Args&&... __args) const
      noexcept(noexcept(__attrs_.query(std::forward<_Query>(__query), std::forward<_Args>(__args)...))) {
    return __attrs_.query(std::forward<_Query>(__query), std::forward<_Args>(__args)...);
  }

  template <class _Tag, class... _Envs>
  static constexpr bool __is_inline = __completes_inline<_Child, _Tag, __written_env<_State, _Envs>...>;

  // The written queries can change which channels are present, e.g. by
  // supplying a stop token to a run_loop schedule sender.
  template <class _Tag, class... _Envs>
  static constexpr bool __sends = requires {
    requires completion_signatures_of_t<_Child&&, __written_env<_State, _Envs>...>::__count_of(_Tag()) != 0;
  };

  template <__completion_tag _Tag, class... _Envs>
    requires __sends<_Tag, _Envs...>
  _LIBCPP_HIDE_FROM_ABI constexpr auto query(get_completion_scheduler_t<_Tag>, _Envs&&... __envs) const noexcept
      -> decltype(execution::get_completion_scheduler<_Tag>(
          __attrs_.__env_, __written_env<_State, _Envs&&>{__state_, {std::forward<_Envs>(__envs)}}...)) {
    return execution::get_completion_scheduler<_Tag>(
        __attrs_.__env_, __written_env<_State, _Envs&&>{__state_, {std::forward<_Envs>(__envs)}}...);
  }

  template <__completion_tag _Tag, class... _Envs>
    requires __sends<_Tag, _Envs...>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto query(get_completion_domain_t<_Tag>, _Envs&&...) noexcept
      -> decltype(execution::__compl_domain<_Tag>(std::declval<const _Child&>(),
                                                  std::declval<__written_env<_State, _Envs>>()...)) {
    return {};
  }

  // Knowing the signatures does not in itself identify the agent of an
  // inline completion. A schedule sender can also know the agent.
  template <template <class> class _Query, __completion_tag _Tag>
    requires __resolves_signatures<_State, _Child> && __signature_query<_Child>::__fixed_agent &&
             (same_as<_Query<_Tag>, get_completion_scheduler_t<_Tag>> ||
              same_as<_Query<_Tag>, get_completion_domain_t<_Tag>>)
  _LIBCPP_HIDE_FROM_ABI constexpr auto query(_Query<_Tag> __tag) const noexcept
      -> decltype(this->query(__tag, env<>{})) {
    return this->query(__tag, env<>{});
  }
};

struct __write_env;

template <>
struct __impls_for<__write_env> : __default_impls {
  static constexpr auto __get_attrs =
      []<class _State, class _Child>(const _State& __state, const _Child& __child) noexcept {
        return __write_env_attrs<_State, _Child>{__state, {execution::get_env(__child)}};
      };

  static constexpr auto __get_env =
      []<class _State, class _Rcvr>(auto, const _State& __state, const _Rcvr& __rcvr) noexcept {
        return __written_env<_State, env_of_t<_Rcvr>>{__state, {execution::get_env(__rcvr)}};
      };

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __get_completion_signatures() {
    using _State = __data_type<_Sndr>;
    using _Child = __child_type<_Sndr>;
    if constexpr (sizeof...(_Envs) == 0 && __resolves_signatures<_State, _Child>)
      return execution::get_completion_signatures<_Child, __written_env<_State, env<>>>();
    else
      return execution::get_completion_signatures<_Child, __written_env<_State, _Envs>...>();
  }

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval void __check_types() {
    (void)__get_completion_signatures<_Sndr, _Envs...>();
  }
};

struct __write_env {
  template <sender _Sndr, __queryable _Env>
    requires __movable_value<_Env>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Sndr&& __sndr, _Env&& __env) {
    return execution::__make_sender(__write_env(), std::forward<_Env>(__env), std::forward<_Sndr>(__sndr));
  }

  template <__queryable _Env>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto
  operator()(_Env&& __env) noexcept(noexcept(execution::__bind_sender<__write_env>(std::forward<_Env>(__env))))
      -> decltype(execution::__bind_sender<__write_env>(std::forward<_Env>(__env))) {
    return execution::__bind_sender<__write_env>(std::forward<_Env>(__env));
  }
};

inline constexpr __write_env write_env{};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_WRITE_ENV_H
