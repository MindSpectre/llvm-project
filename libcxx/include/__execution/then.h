// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_THEN_H
#define _LIBCPP___EXECUTION_THEN_H

#include <__concepts/same_as.h>
#include <__config>
#include <__exception/exception.h>
#include <__exception/exception_ptr.h>
#include <__execution/basic_sender.h>
#include <__execution/completion_functions.h>
#include <__execution/completion_signatures.h>
#include <__execution/domain.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/scheduler_queries.h>
#include <__execution/sender.h>
#include <__execution/sender_adaptor_closure.h>
#include <__execution/sender_env.h>
#include <__execution/try_eval.h>
#include <__functional/invoke.h>
#include <__type_traits/conditional.h>
#include <__type_traits/invoke.h>
#include <__type_traits/is_specialization.h>
#include <__type_traits/is_void.h>
#include <__type_traits/remove_cvref.h>
#include <__type_traits/type_list.h>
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

// [exec.then]
template <class _Selected, class _Fn>
struct __then_signatures {
  template <class _Tag, class... _Args>
  _LIBCPP_HIDE_FROM_ABI static consteval auto operator()(_Tag (*)(_Args...)) {
    if constexpr (!same_as<_Tag, _Selected>)
      return completion_signatures<_Tag(_Args...)>{};
    else if constexpr (!is_invocable_v<_Fn, _Args...>)
      return execution::__signature_error<exception>();
    else if constexpr (is_nothrow_invocable_v<_Fn, _Args...>)
      return execution::__set_value_signatures<invoke_result_t<_Fn, _Args...>>();
    else
      return execution::__set_value_signatures<invoke_result_t<_Fn, _Args...>, set_error_t(exception_ptr)>();
  }
};

// [exec.snd.general] A completion can come from several different channels
// of the child. Combine their domains, but only report a scheduler if the
// completion has a single source.
template <class _Child, class _Map>
struct __mapped_attrs {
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

  // A domain query sees a const reference to the receiver environment.
  // Reuse the signature computation for an enclosing adaptor's forwarding
  // wrapper, which is returned by value. Other environments can be borrowed.
  template <class _Env>
  using __child_env =
      __fwd_env_t<_If<__is_specialization_v<remove_cvref_t<_Env>, __fwd_env>, remove_cvref_t<_Env>, _Env>>;

  template <__completion_tag _Tag, class... _Envs>
    requires(sizeof...(_Envs) <= 1)
  _LIBCPP_HIDE_FROM_ABI static consteval auto __sources() {
    using _Input  = decltype(execution::get_completion_signatures<_Child&&, __child_env<_Envs>...>());
    auto __filter = []<class _Sig>(_Sig* __sig) {
      if constexpr (decltype(_Map()(__sig))::__count_of(_Tag()) != 0)
        return completion_signatures<_Sig>{};
      else
        return completion_signatures<>{};
    };
    return []<class... _Sigs>(completion_signatures<_Sigs...>) {
      return __unique_types_t<__type_list, typename __signature_traits<_Sigs>::__tag...>{};
    }(execution::__map_signatures(_Input(), __filter));
  }

  template <class _Tag, class... _Envs>
  static constexpr bool __is_inline =
      execution::__all_inline<_Child, __child_env<_Envs>...>(__sources<_Tag, _Envs...>());

  template <class _Source>
  static _Source __single(__type_list<_Source>);

  template <class _Tag, class... _Envs, class _Source = decltype(__single(__sources<_Tag, _Envs...>()))>
  _LIBCPP_HIDE_FROM_ABI constexpr auto query(get_completion_scheduler_t<_Tag>, _Envs&&... __envs) const noexcept
      -> decltype(execution::get_completion_scheduler<_Source>(
          __attrs_.__env_, __fwd_env_t<_Envs&&>{std::forward<_Envs>(__envs)}...)) {
    return execution::get_completion_scheduler<_Source>(
        __attrs_.__env_, __fwd_env_t<_Envs&&>{std::forward<_Envs>(__envs)}...);
  }

  template <class _Source, class... _Envs>
  using __domain = decltype(execution::__compl_domain<_Source>(
      std::declval<const _Child&>(), std::declval<__child_env<_Envs>>()...));

  template <class... _Envs, class... _Sources>
    requires(sizeof...(_Sources) != 0)
  static auto __domains(__type_list<_Sources...>)
      -> decltype(execution::__common_domain(__domain<_Sources, _Envs...>()...));

  template <class _Tag, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto query(get_completion_domain_t<_Tag>, _Envs&&...) noexcept
      -> decltype(__domains<_Envs...>(__sources<_Tag, _Envs...>())) {
    return {};
  }
};

template <class _Selected>
struct __then_impls : __default_impls {
  static constexpr auto __get_attrs = []<class _Fn, class _Child>(const _Fn&, const _Child& __child) noexcept {
    return __mapped_attrs<_Child, __then_signatures<_Selected, _Fn>>{{execution::get_env(__child)}};
  };

  static constexpr auto __complete =
      []<class _Fn, class _Tag, class... _Args>(auto, _Fn& __fn, auto& __rcvr, _Tag, _Args&&... __args) noexcept {
        if constexpr (same_as<_Tag, _Selected>) {
          execution::__try_eval(__rcvr, [&]() noexcept(is_nothrow_invocable_v<_Fn, _Args...>) {
            if constexpr (is_void_v<invoke_result_t<_Fn, _Args...>>)
              (std::invoke(std::move(__fn), std::forward<_Args>(__args)...), execution::set_value(std::move(__rcvr)));
            else
              execution::set_value(std::move(__rcvr), std::invoke(std::move(__fn), std::forward<_Args>(__args)...));
          });
        } else {
          _Tag()(std::move(__rcvr), std::forward<_Args>(__args)...);
        }
      };

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __get_completion_signatures() {
    using _Fn = remove_cvref_t<__data_type<_Sndr>>;
    return execution::__map_signatures(
        execution::get_completion_signatures<__child_type<_Sndr>, __fwd_env_t<_Envs>...>(),
        __then_signatures<_Selected, _Fn>{});
  }

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval void __check_types() {
    (void)__get_completion_signatures<_Sndr, _Envs...>();
  }
};

template <class _Tag>
struct __then_adaptor {
  template <sender _Sndr, __movable_value _Fn>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Sndr&& __sndr, _Fn&& __fn) {
    return execution::__make_sender(_Tag(), std::forward<_Fn>(__fn), std::forward<_Sndr>(__sndr));
  }

  template <class _Fn>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto
  operator()(_Fn&& __fn) noexcept(noexcept(execution::__bind_sender<_Tag>(std::forward<_Fn>(__fn))))
      -> decltype(execution::__bind_sender<_Tag>(std::forward<_Fn>(__fn))) {
    return execution::__bind_sender<_Tag>(std::forward<_Fn>(__fn));
  }
};

struct then_t : __then_adaptor<then_t> {};
struct upon_error_t : __then_adaptor<upon_error_t> {};
struct upon_stopped_t : __then_adaptor<upon_stopped_t> {};

// These continuations run on the child's completion agent and forward
// its environment. A known signature dependency survives the mapping.
template <class _Tag, class _Fn, class _Child>
  requires(same_as<_Tag, then_t> || same_as<_Tag, upon_error_t> || same_as<_Tag, upon_stopped_t>) && requires {
    typename __signature_query<_Child>::type;
  }
struct __signature_query<__basic_sender<_Tag, _Fn, _Child>> {
  using type                          = typename __signature_query<_Child>::type;
  static constexpr bool __fixed_agent = requires { requires __signature_query<_Child>::__fixed_agent; };
};

template <>
struct __impls_for<then_t> : __then_impls<set_value_t> {};
template <>
struct __impls_for<upon_error_t> : __then_impls<set_error_t> {};
template <>
struct __impls_for<upon_stopped_t> : __then_impls<set_stopped_t> {};

inline constexpr then_t then{};
inline constexpr upon_error_t upon_error{};
inline constexpr upon_stopped_t upon_stopped{};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_THEN_H
