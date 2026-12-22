// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_TRY_EVAL_H
#define _LIBCPP___EXECUTION_TRY_EVAL_H

#include <__config>
#include <__exception/exception_ptr.h>
#include <__exception/operations.h>
#include <__execution/completion_functions.h>
#include <__execution/completion_signatures.h>
#include <__type_traits/is_const.h>
#include <__type_traits/is_void.h>
#include <__type_traits/is_volatile.h>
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

// [exec.snd.expos], SET-VALUE
template <class _Result, class... _Other>
_LIBCPP_HIDE_FROM_ABI consteval auto __set_value_signatures() {
  if constexpr (is_void_v<_Result>)
    return completion_signatures<set_value_t(), _Other...>{};
  // A by-value parameter would discard top-level cv-qualifiers and
  // could select the wrong overload of the next continuation.
  else if constexpr (is_const_v<_Result> || is_volatile_v<_Result>)
    return completion_signatures<set_value_t(_Result&&), _Other...>{};
  else
    return completion_signatures<set_value_t(_Result), _Other...>{};
}

// [exec.snd.expos], TRY-EVAL
template <class _Rcvr, class _Fn>
_LIBCPP_HIDE_FROM_ABI constexpr void __try_eval([[maybe_unused]] _Rcvr& __rcvr, _Fn&& __fn) noexcept {
#  if _LIBCPP_HAS_EXCEPTIONS
  if constexpr (!noexcept(std::forward<_Fn>(__fn)())) {
    try {
      std::forward<_Fn>(__fn)();
    } catch (...) {
      execution::set_error(std::move(__rcvr), std::current_exception());
    }
  } else
#  endif
  {
    std::forward<_Fn>(__fn)();
  }
}

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_TRY_EVAL_H
