// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___STOP_TOKEN_NEVER_STOP_TOKEN_H
#define _LIBCPP___STOP_TOKEN_NEVER_STOP_TOKEN_H

#include <__config>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_THREADS && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

class never_stop_token {
  struct __callback_type {
    _LIBCPP_HIDE_FROM_ABI explicit __callback_type(never_stop_token, auto&&) noexcept {}
  };

public:
  template <class>
  using callback_type = __callback_type;

  [[nodiscard]] _LIBCPP_HIDE_FROM_ABI static constexpr bool stop_requested() noexcept { return false; }
  [[nodiscard]] _LIBCPP_HIDE_FROM_ABI static constexpr bool stop_possible() noexcept { return false; }

  [[nodiscard]] _LIBCPP_HIDE_FROM_ABI bool operator==(const never_stop_token&) const = default;
};

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_THREADS && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___STOP_TOKEN_NEVER_STOP_TOKEN_H
