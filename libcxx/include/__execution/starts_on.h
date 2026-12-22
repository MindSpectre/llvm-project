// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_STARTS_ON_H
#define _LIBCPP___EXECUTION_STARTS_ON_H

#include <__concepts/same_as.h>
#include <__config>
#include <__execution/basic_sender.h>
#include <__execution/completion_functions.h>
#include <__execution/continues_on.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/just.h>
#include <__execution/let.h>
#include <__execution/scheduler.h>
#include <__execution/scheduler_queries.h>
#include <__execution/sender.h>
#include <__execution/sender_env.h>
#include <__type_traits/decay.h>
#include <__type_traits/is_nothrow_constructible.h>
#include <__type_traits/is_specialization.h>
#include <__type_traits/remove_cvref.h>
#include <__type_traits/type_identity.h>
#include <__type_traits/type_list.h>
#include <__utility/declval.h>
#include <__utility/forward.h>
#include <__utility/forward_like.h>
#include <__utility/move.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.starts.on]
// Defer just() until instantiation. When Clang 22 instantiates the empty
// sender in the std module, its connect member is unusable by importers.
template <class _Sndr, class _Just = just_t>
_LIBCPP_HIDE_FROM_ABI constexpr auto __starts_on_transform(_Sndr&& __sndr, _Just __just = execution::just) {
  auto&& [__tag, __sch, __child] = std::forward<_Sndr>(__sndr);
  return execution::let_value(
      execution::continues_on(__just(), __sch),
      [__next = auto(std::forward_like<_Sndr>(__child))]() mutable noexcept(
          is_nothrow_move_constructible_v<decay_t<_Sndr>>) { return std::move(__next); });
}

struct starts_on_t {
  template <scheduler _Sch, sender _Sndr>
    requires __movable_value<_Sch>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Sch&& __sch, _Sndr&& __sndr) {
    return execution::__make_sender(starts_on_t(), std::forward<_Sch>(__sch), std::forward<_Sndr>(__sndr));
  }

  template <sender _Sndr>
    requires same_as<tag_of_t<_Sndr>, starts_on_t> && (__builtin_structured_binding_size(remove_cvref_t<_Sndr>) == 3)
  _LIBCPP_HIDE_FROM_ABI static constexpr auto transform_sender(set_value_t, _Sndr&& __sndr, const auto&) {
    return execution::__starts_on_transform(std::forward<_Sndr>(__sndr));
  }
};

inline constexpr starts_on_t starts_on{};

template <class _Sch, class _Child>
struct __starts_on_attrs {
  using _Sender  = __basic_sender<starts_on_t, _Sch, _Child>;
  using _Lowered = decltype(execution::__starts_on_transform(std::declval<_Sender>()));
  using _Attrs   = env_of_t<_Lowered>;
  env_of_t<__child_type<_Lowered>> __schedule_;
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

  // Use let_value's completion sources for scheduling failures and inline
  // completions, including failures while connecting the child.
  template <__completion_tag _Tag, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto query(get_completion_domain_t<_Tag> __tag, _Envs&&... __envs) noexcept
      -> decltype(_Attrs::query(__tag, std::forward<_Envs>(__envs)...)) {
    return {};
  }

  template <class _Tag, class... _Envs>
  using __sources = typename _Attrs::template __sources<_Tag, _Envs...>;

  // Cancellation and an inline stopped completion can both originate
  // on the same run_loop. Only combine channels of the scheduling step.
  template <__completion_tag _First, __completion_tag... _Rest>
    requires(sizeof...(_Rest) == 0 || decltype(__schedule_)::__same_scheduler)
  static _First __source(__type_list<_First, _Rest...>);

  template <class _Tag, class... _Envs, class _Source = decltype(__source(__sources<_Tag, _Envs...>()))>
  _LIBCPP_HIDE_FROM_ABI constexpr auto query(get_completion_scheduler_t<_Tag>, _Envs&&... __envs) const noexcept
      -> decltype(execution::get_completion_scheduler<_Source>(
          __schedule_, __fwd_env_t<_Envs&&>{std::forward<_Envs>(__envs)}...)) {
    return execution::get_completion_scheduler<_Source>(
        __schedule_, __fwd_env_t<_Envs&&>{std::forward<_Envs>(__envs)}...);
  }

  // Unlike a general let_value continuation, the child already exists.
  // It may complete on a different scheduler from the one that starts it.
  template <class _Env>
  using __inner_env = typename _Attrs::template __mapping<_Env>::template __inner_env<_Env&&>;

  template <class _Tag, class... _Envs>
    requires same_as<__sources<_Tag, _Envs...>, __type_list<type_identity<_Child>>>
  _LIBCPP_HIDE_FROM_ABI constexpr auto query(get_completion_scheduler_t<_Tag>, _Envs&&... __envs) const noexcept
      -> decltype(auto(
          execution::get_completion_scheduler<_Tag>(__attrs_.__env_, std::declval<__inner_env<_Envs>>()...))) {
    return execution::get_completion_scheduler<_Tag>(
        __attrs_.__env_,
        __inner_env<_Envs>{
            execution::__let_env<set_value_t>(__schedule_, __fwd_env_t<_Envs&&>{std::forward<_Envs>(__envs)}),
            {std::forward<_Envs>(__envs)}}...);
  }
};

template <>
struct __impls_for<starts_on_t> : __default_impls {
  static constexpr auto __get_attrs = []<class _Sch, class _Child>(const _Sch& __sch, const _Child& __child) noexcept {
    return __starts_on_attrs<_Sch, _Child>{{__sch, {}}, {execution::get_env(__child)}};
  };

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __get_completion_signatures() {
    using _Lowered = decltype(execution::__starts_on_transform(std::declval<_Sndr>()));
    return execution::get_completion_signatures<_Lowered, _Envs...>();
  }

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval void __check_types() {
    (void)__get_completion_signatures<_Sndr, _Envs...>();
  }
};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_STARTS_ON_H
