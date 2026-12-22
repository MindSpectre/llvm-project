// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_SYNC_WAIT_WITH_VARIANT_H
#define _LIBCPP___EXECUTION_SYNC_WAIT_WITH_VARIANT_H

#include <__config>
#include <__execution/get_completion_signatures.h>
#include <__execution/into_variant.h>
#include <__execution/sender.h>
#include <__execution/sync_wait.h>
#include <__utility/forward.h>
#include <__utility/move.h>
#include <optional>
#include <tuple>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION && _LIBCPP_HAS_THREADS

_LIBCPP_BEGIN_NAMESPACE_STD

namespace this_thread {

// [exec.sync.wait.var]
// Gather the original sender's alternatives. Applying value_types_of_t to
// into_variant(sndr) would wrap the variant in another variant of a tuple.
template <class _Sndr>
using __sync_wait_with_variant_result_t = optional<execution::value_types_of_t<_Sndr, __sync_wait_env>>;

struct sync_wait_with_variant_t {
  template <execution::sender _Sndr>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Sndr&& __sndr) {
    using _Adapted = decltype(execution::into_variant(std::forward<_Sndr>(__sndr)));
    if constexpr (!execution::sender_in<_Adapted, __sync_wait_env>)
      static_assert(false, "sync_wait_with_variant requires sender_in for into_variant in the sync_wait environment");
    else if constexpr (!requires { typename __sync_wait_with_variant_result_t<_Sndr>; })
      static_assert(false, "sync_wait_with_variant requires a valid result type");
    else
      return this_thread::__apply_sync_wait<sync_wait_with_variant_t, __sync_wait_with_variant_result_t<_Sndr>>(
          std::forward<_Sndr>(__sndr));
  }

  template <execution::sender _Sndr>
  _LIBCPP_HIDE_FROM_ABI static __sync_wait_with_variant_result_t<_Sndr> apply_sender(_Sndr&& __sndr) {
    using _Result  = __sync_wait_with_variant_result_t<_Sndr>;
    using _Adapted = decltype(execution::into_variant(std::forward<_Sndr>(__sndr)));
    if constexpr (!requires { typename __sync_wait_result_t<_Adapted>; })
      static_assert(false, "sync_wait requires exactly one value completion signature after into_variant");
    else if (auto __value = this_thread::sync_wait(execution::into_variant(std::forward<_Sndr>(__sndr))))
      return _Result(std::move(std::get<0>(*__value)));
    return nullopt;
  }
};

inline constexpr sync_wait_with_variant_t sync_wait_with_variant{};

} // namespace this_thread

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION && _LIBCPP_HAS_THREADS

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_SYNC_WAIT_WITH_VARIANT_H
