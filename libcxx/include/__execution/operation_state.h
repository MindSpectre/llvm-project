// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_OPERATION_STATE_H
#define _LIBCPP___EXECUTION_OPERATION_STATE_H

#include <__concepts/derived_from.h>
#include <__config>
#include <__type_traits/is_reference.h>
#include <__type_traits/is_void.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.opstate.start]
struct start_t {
  template <class _Op>
    requires is_lvalue_reference_v<_Op> && requires(_Op&& __op) { __op.start(); }
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Op&& __op) noexcept {
    static_assert(noexcept(__op.start()), "start must be noexcept");
    static_assert(is_void_v<decltype(__op.start())>, "start must return void");
    __op.start();
  }
};

inline constexpr start_t start{};

// [exec.opstate.general]
struct operation_state_tag {};

template <class _Op>
concept operation_state =
    derived_from<typename _Op::operation_state_concept, operation_state_tag> &&
    requires(_Op& __op) { execution::start(__op); };

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___EXECUTION_OPERATION_STATE_H
