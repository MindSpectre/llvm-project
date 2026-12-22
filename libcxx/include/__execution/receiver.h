// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_RECEIVER_H
#define _LIBCPP___EXECUTION_RECEIVER_H

#include <__concepts/constructible.h>
#include <__concepts/derived_from.h>
#include <__concepts/same_as.h>
#include <__config>
#include <__execution/completion_signatures.h>
#include <__execution/env.h>
#include <__type_traits/is_nothrow_constructible.h>
#include <__type_traits/remove_cvref.h>
#include <__utility/declval.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.recv.concepts]
struct receiver_tag {};

template <class _Rcvr>
concept receiver =
    derived_from<typename remove_cvref_t<_Rcvr>::receiver_concept, receiver_tag> &&
    requires(const remove_cvref_t<_Rcvr>& __rcvr) {
      { execution::get_env(__rcvr) } -> __queryable;
    } && move_constructible<remove_cvref_t<_Rcvr>> && constructible_from<remove_cvref_t<_Rcvr>, _Rcvr> &&
    is_nothrow_move_constructible_v<remove_cvref_t<_Rcvr>>;

template <class _Signature, class _Rcvr>
inline constexpr bool __valid_completion_for = false;

template <class _Tag, class... _Args, class _Rcvr>
inline constexpr bool __valid_completion_for<_Tag(_Args...), _Rcvr> =
    requires { std::declval<_Tag>()(std::declval<remove_cvref_t<_Rcvr>>(), std::declval<_Args>()...); };

template <class _Rcvr, class... _Sigs>
  requires(__valid_completion_for<_Sigs, _Rcvr> && ...)
void __check_completions(completion_signatures<_Sigs...>*);

template <class _Rcvr, class _Completions>
concept __receiver_of =
    receiver<_Rcvr> && requires(_Completions* __completions) { execution::__check_completions<_Rcvr>(__completions); };

template <class _Rcvr, class _ChildOp>
concept inlinable_receiver = receiver<_Rcvr> && requires(_ChildOp* __child) {
  { remove_cvref_t<_Rcvr>::make_receiver_for(__child) } noexcept -> same_as<remove_cvref_t<_Rcvr>>;
};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___EXECUTION_RECEIVER_H
