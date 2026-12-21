// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_COMPLETION_FUNCTIONS_H
#define _LIBCPP___EXECUTION_COMPLETION_FUNCTIONS_H

#include <__config>
#include <__type_traits/is_const.h>
#include <__type_traits/is_reference.h>
#include <__type_traits/is_void.h>
#include <__utility/forward.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

template <class _Rcvr>
concept __non_const_rvalue = !is_lvalue_reference_v<_Rcvr> && !is_const_v<_Rcvr>;

// Deduce the return type so the noexcept and void mandates are checked even in
// unevaluated calls. Only the receiver category and member lookup constrain the call.

// [exec.set.value]
struct set_value_t {
  template <__non_const_rvalue _Rcvr, class... _Values>
    requires requires(_Rcvr&& __rcvr, _Values&&... __values) {
      std::forward<_Rcvr>(__rcvr).set_value(std::forward<_Values>(__values)...);
    }
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Rcvr&& __rcvr, _Values&&... __values) noexcept {
    static_assert(noexcept(std::forward<_Rcvr>(__rcvr).set_value(std::forward<_Values>(__values)...)),
                  "set_value must be noexcept");
    static_assert(is_void_v<decltype(std::forward<_Rcvr>(__rcvr).set_value(std::forward<_Values>(__values)...))>,
                  "set_value must return void");
    std::forward<_Rcvr>(__rcvr).set_value(std::forward<_Values>(__values)...);
  }
};

// [exec.set.error]
struct set_error_t {
  template <__non_const_rvalue _Rcvr, class _Error>
    requires requires(_Rcvr&& __rcvr, _Error&& __error) {
      std::forward<_Rcvr>(__rcvr).set_error(std::forward<_Error>(__error));
    }
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Rcvr&& __rcvr, _Error&& __error) noexcept {
    static_assert(
        noexcept(std::forward<_Rcvr>(__rcvr).set_error(std::forward<_Error>(__error))), "set_error must be noexcept");
    static_assert(is_void_v<decltype(std::forward<_Rcvr>(__rcvr).set_error(std::forward<_Error>(__error)))>,
                  "set_error must return void");
    std::forward<_Rcvr>(__rcvr).set_error(std::forward<_Error>(__error));
  }
};

// [exec.set.stopped]
struct set_stopped_t {
  template <__non_const_rvalue _Rcvr>
    requires requires(_Rcvr&& __rcvr) { std::forward<_Rcvr>(__rcvr).set_stopped(); }
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Rcvr&& __rcvr) noexcept {
    static_assert(noexcept(std::forward<_Rcvr>(__rcvr).set_stopped()), "set_stopped must be noexcept");
    static_assert(is_void_v<decltype(std::forward<_Rcvr>(__rcvr).set_stopped())>, "set_stopped must return void");
    std::forward<_Rcvr>(__rcvr).set_stopped();
  }
};

inline constexpr set_value_t set_value{};
inline constexpr set_error_t set_error{};
inline constexpr set_stopped_t set_stopped{};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___EXECUTION_COMPLETION_FUNCTIONS_H
