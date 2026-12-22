// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_SCHEDULER_H
#define _LIBCPP___EXECUTION_SCHEDULER_H

#include <__concepts/copyable.h>
#include <__concepts/derived_from.h>
#include <__concepts/equality_comparable.h>
#include <__concepts/same_as.h>
#include <__config>
#include <__execution/env.h>
#include <__execution/sender.h>
#include <__type_traits/remove_cvref.h>
#include <__type_traits/remove_reference.h>
#include <__utility/declval.h>
#include <__utility/forward.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.schedule]
struct schedule_t {
  template <class _Sch>
    requires requires(_Sch&& __sch) { std::forward<_Sch>(__sch).schedule(); }
  _LIBCPP_HIDE_FROM_ABI static constexpr decltype(auto)
  operator()(_Sch&& __sch) noexcept(noexcept(std::forward<_Sch>(__sch).schedule())) {
    static_assert(sender<decltype(std::forward<_Sch>(__sch).schedule())>, "schedule must return a sender");
    return std::forward<_Sch>(__sch).schedule();
  }
};

inline constexpr schedule_t schedule{};

enum class forward_progress_guarantee { concurrent, parallel, weakly_parallel };
struct get_forward_progress_guarantee_t;

// [exec.sched]
struct scheduler_tag {};

// Probe the members directly. The public progress query is itself constrained
// by scheduler, and the public schedule call mandates a sender result.
template <class _Sch>
concept scheduler =
    derived_from<typename remove_cvref_t<_Sch>::scheduler_concept, scheduler_tag> && __queryable<_Sch> &&
    requires(_Sch&& __sch, const remove_reference_t<_Sch>& __csch, const get_forward_progress_guarantee_t& __tag) {
      { std::forward<_Sch>(__sch).schedule() } -> sender;
      // The progress query takes the named scheduler as an lvalue.
      { __sch.schedule() } -> sender;
      { __csch.query(__tag) } -> same_as<forward_progress_guarantee>;
    } && equality_comparable<remove_cvref_t<_Sch>> && copyable<remove_cvref_t<_Sch>>;

template <scheduler _Sch>
using schedule_result_t = decltype(execution::schedule(std::declval<_Sch>()));

// [exec.get.fwd.progress]
struct get_forward_progress_guarantee_t {
  template <scheduler _Sch>
  _LIBCPP_HIDE_FROM_ABI constexpr auto operator()(_Sch&& __sch) const noexcept {
    const auto& __csch = __sch;
    static_assert(noexcept(__csch.query(*this)), "get_forward_progress_guarantee must be noexcept");
    return __csch.query(*this);
  }
};

inline constexpr get_forward_progress_guarantee_t get_forward_progress_guarantee{};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___EXECUTION_SCHEDULER_H
