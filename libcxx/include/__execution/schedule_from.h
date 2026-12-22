// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_SCHEDULE_FROM_H
#define _LIBCPP___EXECUTION_SCHEDULE_FROM_H

#include <__config>
#include <__execution/basic_sender.h>
#include <__execution/completion_signatures.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/sender.h>
#include <__execution/sender_env.h>
#include <__execution/then.h>
#include <__utility/forward.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.schedule.from]
struct schedule_from_t;

struct __schedule_from_map {
  template <class _Sig>
  _LIBCPP_HIDE_FROM_ABI static consteval auto operator()(_Sig*) {
    return completion_signatures<_Sig>{};
  }
};

template <>
struct __impls_for<schedule_from_t> : __default_impls {
  static constexpr auto __get_attrs = []<class _Child>(const auto&, const _Child& __child) noexcept {
    return __mapped_attrs<_Child, __schedule_from_map>{{execution::get_env(__child)}};
  };

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __get_completion_signatures() {
    return execution::get_completion_signatures<__child_type<_Sndr>, __fwd_env_t<_Envs>...>();
  }
};

struct schedule_from_t {
  template <sender _Sndr>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Sndr&& __sndr) {
    return execution::__make_sender(schedule_from_t(), {}, std::forward<_Sndr>(__sndr));
  }
};

inline constexpr schedule_from_t schedule_from{};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_SCHEDULE_FROM_H
