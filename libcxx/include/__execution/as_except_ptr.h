// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_AS_EXCEPT_PTR_H
#define _LIBCPP___EXECUTION_AS_EXCEPT_PTR_H

#include <__concepts/same_as.h>
#include <__config>
#include <__exception/exception_ptr.h>
#include <__system_error/error_code.h>
#include <__system_error/system_error.h>
#include <__type_traits/decay.h>
#include <__utility/forward.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.general], AS-EXCEPT-PTR
template <class _Error>
_LIBCPP_HIDE_FROM_ABI exception_ptr __as_except_ptr(_Error&& __err) {
  if constexpr (same_as<decay_t<_Error>, exception_ptr>)
    return std::forward<_Error>(__err);
  else if constexpr (same_as<decay_t<_Error>, error_code>)
    return std::make_exception_ptr(system_error(std::forward<_Error>(__err)));
  else
    return std::make_exception_ptr(std::forward<_Error>(__err));
}

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_AS_EXCEPT_PTR_H
