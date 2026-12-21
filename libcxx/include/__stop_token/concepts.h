// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___STOP_TOKEN_CONCEPTS_H
#define _LIBCPP___STOP_TOKEN_CONCEPTS_H

#include <__concepts/copyable.h>
#include <__concepts/equality_comparable.h>
#include <__concepts/same_as.h>
#include <__config>
#include <__type_traits/integral_constant.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_THREADS && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

template <class _Token, class _Callback>
using stop_callback_for_t = typename _Token::template callback_type<_Callback>;

template <template <class> class>
struct __check_stop_callback_type;

template <class _Token>
concept stoppable_token = requires(const _Token __tok) {
  typename __check_stop_callback_type<_Token::template callback_type>;
  { __tok.stop_requested() } noexcept -> same_as<bool>;
  { __tok.stop_possible() } noexcept -> same_as<bool>;
  { _Token(__tok) } noexcept;
} && copyable<_Token> && equality_comparable<_Token>;

template <class _Token>
concept unstoppable_token =
    stoppable_token<_Token> && requires(const _Token __tok) { requires bool_constant<!__tok.stop_possible()>::value; };

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_THREADS && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___STOP_TOKEN_CONCEPTS_H
