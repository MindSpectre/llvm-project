// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_STOPPED_AS_OPTIONAL_H
#define _LIBCPP___EXECUTION_STOPPED_AS_OPTIONAL_H

#include <__concepts/same_as.h>
#include <__config>
#include <__exception/exception.h>
#include <__execution/basic_sender.h>
#include <__execution/completion_functions.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/just.h>
#include <__execution/let.h>
#include <__execution/scheduler_queries.h>
#include <__execution/sender.h>
#include <__execution/sender_adaptor_closure.h>
#include <__execution/sender_env.h>
#include <__execution/then.h>
#include <__type_traits/is_constructible.h>
#include <__type_traits/is_nothrow_constructible.h>
#include <__type_traits/is_specialization.h>
#include <__type_traits/remove_cvref.h>
#include <__type_traits/type_list.h>
#include <__utility/declval.h>
#include <__utility/forward.h>
#include <__utility/forward_like.h>
#include <__utility/in_place.h>
#include <optional>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.stopped.opt]
template <class _Child, class... _Envs>
concept __optional_sender =
    __single_sender<_Child, __fwd_env_t<_Envs>...> &&
    (!same_as<void, __single_sender_value_type<_Child, __fwd_env_t<_Envs>...>>);

template <class _Value>
struct __engage_optional {
  template <class... _Args>
    requires is_constructible_v<_Value, _Args...>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto
  operator()(_Args&&... __args) noexcept(is_nothrow_constructible_v<_Value, _Args...>) {
    return optional<_Value>(in_place, std::forward<_Args>(__args)...);
  }
};

template <class _Value>
struct __just_empty_optional {
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()() noexcept { return execution::just(optional<_Value>()); }
};

template <class... _Envs, class _Child>
_LIBCPP_HIDE_FROM_ABI constexpr auto __stopped_as_optional_transform(_Child&& __child) {
  if constexpr (!__optional_sender<_Child&&, _Envs...>) {
    return __not_a_sender{};
  } else {
    using _Value = __single_sender_value_type<_Child&&, __fwd_env_t<_Envs>...>;
    return execution::let_stopped(
        execution::then(std::forward<_Child>(__child), __engage_optional<_Value>{}), __just_empty_optional<_Value>{});
  }
}

struct stopped_as_optional_t : sender_adaptor_closure<stopped_as_optional_t> {
  template <sender _Sndr>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Sndr&& __sndr) {
    return execution::__make_sender(stopped_as_optional_t(), {}, std::forward<_Sndr>(__sndr));
  }

  template <sender _Sndr, class _Env>
    requires same_as<tag_of_t<_Sndr>, stopped_as_optional_t> &&
             (__builtin_structured_binding_size(remove_cvref_t<_Sndr>) == 3)
  _LIBCPP_HIDE_FROM_ABI static constexpr auto transform_sender(set_value_t, _Sndr&& __sndr, _Env&&) {
    auto&& [__tag, __data, __child] = std::forward<_Sndr>(__sndr);
    return execution::__stopped_as_optional_transform<_Env&&>(std::forward_like<_Sndr>(__child));
  }
};

inline constexpr stopped_as_optional_t stopped_as_optional{};

template <class _Child>
  requires requires { typename __signature_query<_Child>::type; }
struct __signature_query<__basic_sender<stopped_as_optional_t, __empty_data, _Child>> : __signature_query<_Child> {};

template <class _Child>
struct __stopped_as_optional_attrs {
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

  // Use the transformed sender's completion sources without copying or moving the child.
  template <class... _Envs>
  using __lowered = decltype(execution::__stopped_as_optional_transform<_Envs...>(std::declval<_Child>()));

  template <class _Tag, class... _Envs>
  static constexpr bool __is_inline = __completes_inline<__lowered<_Envs...>, _Tag, _Envs...>;

  template <__completion_tag _Tag, class... _Envs, class _Attrs = env_of_t<__lowered<_Envs...>>>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto query(get_completion_domain_t<_Tag> __tag, _Envs&&... __envs) noexcept
      -> decltype(_Attrs::query(__tag, std::forward<_Envs>(__envs)...)) {
    return {};
  }

  // Both schedule and continues_on can guarantee that all channels run
  // on one loop. The latter's input can still have arbitrary dependencies.
  static constexpr bool __same_scheduler = requires { requires __signature_query<_Child>::__fixed_agent; } || requires {
    requires remove_cvref_t<env_of_t<_Child>>::__same_scheduler;
  };

  template <__completion_tag _First, __completion_tag... _Rest>
    requires(sizeof...(_Rest) == 0 || __same_scheduler)
  static _First __source(__type_list<_First, _Rest...>);

  template <class _Tag,
            class... _Envs,
            class _Let     = env_of_t<__lowered<_Envs...>>,
            class _Then    = env_of_t<__child_type<__lowered<_Envs...>>>,
            class _Channel = decltype(__source(typename _Let::template __sources<_Tag, _Envs...>())),
            class _Source  = decltype(__source(_Then::template __sources<_Channel, __fwd_env_t<_Envs>...>()))>
  _LIBCPP_HIDE_FROM_ABI constexpr auto query(get_completion_scheduler_t<_Tag>, _Envs&&... __envs) const noexcept
      -> decltype(execution::get_completion_scheduler<_Source>(
          __attrs_.__env_, __fwd_env_t<_Envs&&>{std::forward<_Envs>(__envs)}...)) {
    return execution::get_completion_scheduler<_Source>(
        __attrs_.__env_, __fwd_env_t<_Envs&&>{std::forward<_Envs>(__envs)}...);
  }
};

template <>
struct __impls_for<stopped_as_optional_t> : __default_impls {
  static constexpr auto __get_attrs = []<class _Child>(const auto&, const _Child& __child) noexcept {
    return __stopped_as_optional_attrs<_Child>{{execution::get_env(__child)}};
  };

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval void __check_types() {
    __default_impls::__check_types<_Sndr, _Envs...>();
    if constexpr (!__optional_sender<__child_type<_Sndr>, _Envs...>)
      (void)execution::__signature_error<exception>();
  }

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __get_completion_signatures() {
    using _Child = __child_type<_Sndr>;
    using _Query = __signature_query<remove_cvref_t<_Child>>;
    // Mapping stopped to a value can eliminate a schedule sender's only
    // signature dependency. A throwing continuation can preserve it.
    if constexpr (sizeof...(_Envs) == 0 && requires { typename _Query::__stoppable_env; }) {
      if constexpr (requires {
                      requires same_as<completion_signatures_of_t<_Sndr, env<>>,
                                       completion_signatures_of_t<_Sndr, typename _Query::__stoppable_env>>;
                    })
        return execution::get_completion_signatures<_Sndr, env<>>();
      else
        return execution::__signature_error<dependent_sender_error>();
    } else {
      using _Lowered = decltype(execution::__stopped_as_optional_transform<_Envs...>(std::declval<_Child>()));
      if constexpr (sizeof...(_Envs) == 0 && same_as<_Lowered, __not_a_sender>)
        return execution::__signature_error<dependent_sender_error>();
      else
        return execution::get_completion_signatures<_Lowered, _Envs...>();
    }
  }
};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_STOPPED_AS_OPTIONAL_H
