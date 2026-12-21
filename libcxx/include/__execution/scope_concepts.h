// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_SCOPE_CONCEPTS_H
#define _LIBCPP___EXECUTION_SCOPE_CONCEPTS_H

#include <__concepts/constructible.h>
#include <__concepts/copyable.h>
#include <__concepts/movable.h>
#include <__concepts/same_as.h>
#include <__config>
#include <__execution/completion_functions.h>
#include <__execution/completion_signatures.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/operation_state.h>
#include <__execution/sender.h>
#include <__type_traits/is_nothrow_assignable.h>
#include <__type_traits/is_nothrow_constructible.h>
#include <__utility/declval.h>
#include <__utility/move.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.scope.concepts]
template <class _Assoc>
concept scope_association =
    movable<_Assoc> && is_nothrow_move_constructible_v<_Assoc> && is_nothrow_move_assignable_v<_Assoc> &&
    default_initializable<_Assoc> && requires(const _Assoc __assoc) {
      { static_cast<bool>(__assoc) } noexcept;
      { __assoc.try_associate() } -> same_as<_Assoc>;
    };

struct __scope_test_sender {
  using sender_concept = sender_tag;

  template <class>
  _LIBCPP_HIDE_FROM_ABI static consteval auto get_completion_signatures() {
    return completion_signatures<set_value_t()>{};
  }

  template <class _Rcvr>
  struct __operation {
    using operation_state_concept = operation_state_tag;

    _Rcvr __rcvr;

    _LIBCPP_HIDE_FROM_ABI constexpr void start() noexcept { execution::set_value(std::move(__rcvr)); }
  };

  template <class _Rcvr>
  _LIBCPP_HIDE_FROM_ABI constexpr auto connect(_Rcvr __rcvr) const noexcept {
    return __operation<_Rcvr>{std::move(__rcvr)};
  }
};

template <class _Token>
concept scope_token = copyable<_Token> && requires(const _Token __token) {
  { __token.try_associate() } -> scope_association;
  { __token.wrap(std::declval<__scope_test_sender>()) } -> sender_in<env<>>;
};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_SCOPE_CONCEPTS_H
