// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_SENDER_ENV_H
#define _LIBCPP___EXECUTION_SENDER_ENV_H

#include <__concepts/same_as.h>
#include <__config>
#include <__execution/completion_signatures.h>
#include <__execution/domain.h>
#include <__execution/env.h>
#include <__execution/queries.h>
#include <__execution/scheduler_queries.h>
#include <__type_traits/common_type.h>
#include <__type_traits/decay.h>
#include <__type_traits/is_nothrow_constructible.h>
#include <__type_traits/remove_cvref.h>
#include <__type_traits/type_list.h>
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

// [exec.snd.expos]
template <class _Env, class _Tag, class... _Args>
concept __accepts_query = requires(const _Env& __env, _Tag&& __tag, _Args&&... __args) {
  __env.query(std::forward<_Tag>(__tag), std::forward<_Args>(__args)...);
};

// Store the exact result type of get_env. Both reference categories borrow
// the environment. An immovable prvalue initializes the member directly.
template <class _Env>
struct __fwd_env {
  _Env __env_;

  template <class _Tag, class... _Args>
    requires(std::forwarding_query(remove_cvref_t<_Tag>())) && __accepts_query<_Env, _Tag, _Args...>
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) query(_Tag&& __tag, _Args&&... __args) const
      noexcept(noexcept(__env_.query(std::forward<_Tag>(__tag), std::forward<_Args>(__args)...))) {
    return __env_.query(std::forward<_Tag>(__tag), std::forward<_Args>(__args)...);
  }
};

template <class _Env>
__fwd_env(_Env&&) -> __fwd_env<_Env>;

template <class _Env>
using __fwd_env_t = __fwd_env<_Env>;

template <class _Tag, class _Value>
_LIBCPP_HIDE_FROM_ABI constexpr auto
__make_env(_Tag __tag, _Value&& __value) noexcept(noexcept(prop{__tag, std::forward<_Value>(__value)})) {
  return prop{__tag, std::forward<_Value>(__value)};
}

template <class _First, class _Second>
struct __join_env {
  _First __first_;
  _Second __second_;

  template <class _Tag, class... _Args>
    requires __accepts_query<_First, _Tag, _Args...>
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) query(_Tag&& __tag, _Args&&... __args) const
      noexcept(noexcept(__first_.query(std::forward<_Tag>(__tag), std::forward<_Args>(__args)...))) {
    return __first_.query(std::forward<_Tag>(__tag), std::forward<_Args>(__args)...);
  }

  template <class _Tag, class... _Args>
    requires(!__accepts_query<_First, _Tag, _Args...>) && __accepts_query<_Second, _Tag, _Args...>
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) query(_Tag&& __tag, _Args&&... __args) const
      noexcept(noexcept(__second_.query(std::forward<_Tag>(__tag), std::forward<_Args>(__args)...))) {
    return __second_.query(std::forward<_Tag>(__tag), std::forward<_Args>(__args)...);
  }
};

template <class _First, class _Second>
__join_env(_First&&, _Second&&) -> __join_env<_First, _Second>;

template <class _Fn, class _Default, class... _Args>
  requires requires { std::declval<_Fn>()(std::declval<_Args>()...); }
_LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) __call_with_default(_Fn&& __fn, _Default&&, _Args&&... __args) noexcept(
    noexcept(std::forward<_Fn>(__fn)(std::forward<_Args>(__args)...))) {
  return std::forward<_Fn>(__fn)(std::forward<_Args>(__args)...);
}

template <class _Fn, class _Default, class... _Args>
_LIBCPP_HIDE_FROM_ABI constexpr _Default __call_with_default(_Fn&&, _Default&& __value, _Args&&...) noexcept(
    noexcept(static_cast<_Default>(std::forward<_Default>(__value)))) {
  return static_cast<_Default>(std::forward<_Default>(__value));
}

template <class _Tag, class _Env, class _Default>
_LIBCPP_HIDE_FROM_ABI constexpr decltype(auto)
__query_with_default(_Tag, const _Env& __env, _Default&& __value) noexcept(
    noexcept(execution::__call_with_default(_Tag(), std::forward<_Default>(__value), __env))) {
  return execution::__call_with_default(_Tag(), std::forward<_Default>(__value), __env);
}

template <class... _Domains>
_LIBCPP_HIDE_FROM_ABI constexpr auto __common_domain(_Domains&&...) {
  if constexpr (requires { common_type_t<decay_t<_Domains>...>(); })
    return common_type_t<decay_t<_Domains>...>();
  else
    return __unique_types_t<indeterminate_domain, decay_t<_Domains>...>();
}

template <class _Tag, class _Sndr, class... _Envs>
  requires(sizeof...(_Envs) != 0) ||
          requires(const _Sndr& __sndr) { execution::get_completion_domain<_Tag>(execution::get_env(__sndr)); }
_LIBCPP_HIDE_FROM_ABI constexpr auto __compl_domain(const _Sndr& __sndr, _Envs&&... __envs) {
  if constexpr (requires {
                  execution::get_completion_domain<_Tag>(execution::get_env(__sndr), std::forward<_Envs>(__envs)...);
                }) {
    using _Domain =
        decltype(execution::get_completion_domain<_Tag>(execution::get_env(__sndr), std::forward<_Envs>(__envs)...));
    return _Domain();
  } else {
    return indeterminate_domain<>();
  }
}

template <class _Sch>
struct __sched_env {
  _Sch __sch_;

  // Inline children use get_scheduler to identify their completion scheduler.
  _LIBCPP_HIDE_FROM_ABI constexpr _Sch query(get_scheduler_t) const noexcept(is_nothrow_copy_constructible_v<_Sch>) {
    return __sch_;
  }

  _LIBCPP_HIDE_FROM_ABI constexpr _Sch query(get_start_scheduler_t) const
      noexcept(is_nothrow_copy_constructible_v<_Sch>) {
    return __sch_;
  }

  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) query(get_domain_t) const
      noexcept(noexcept(__sch_.query(execution::get_domain)))
    requires requires { __sch_.query(execution::get_domain); }
  {
    return __sch_.query(execution::get_domain);
  }
};

// An adaptor can identify the execution agent of an inline continuation
// before its sender exists. Every source of the queried completion must
// run on the agent that starts the child.
template <class _Child, class _Tag, class... _Envs>
concept __completes_inline = __completion_tag<_Tag> && requires {
  requires remove_cvref_t<env_of_t<_Child>>::template __is_inline<_Tag, _Envs...>;
};

template <class _Child, class... _Envs, class... _Sources>
_LIBCPP_HIDE_FROM_ABI consteval bool __all_inline(__type_list<_Sources...>) {
  return sizeof...(_Sources) != 0 && (__completes_inline<_Child, _Sources, _Envs...> && ...);
}

template <class _Tag>
struct __inline_attrs {
  template <class _Source, class...>
  static constexpr bool __is_inline = same_as<_Source, _Tag>;

  template <class _Env>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto
  query(get_completion_scheduler_t<_Tag>, const _Env& __env) noexcept(noexcept(execution::get_scheduler(__env)))
      -> decltype(execution::get_scheduler(__env)) {
    return execution::get_scheduler(__env);
  }

  template <class _Env>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto query(get_completion_domain_t<_Tag>, const _Env& __env) noexcept {
    return execution::get_domain(__env);
  }
};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_SENDER_ENV_H
