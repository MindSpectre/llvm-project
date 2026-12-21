// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_CONNECT_H
#define _LIBCPP___EXECUTION_CONNECT_H

#include <__config>
#include <__execution/connect_awaitable.h>
#include <__execution/domain.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/operation_state.h>
#include <__execution/receiver.h>
#include <__utility/declval.h>
#include <__utility/forward.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.connect]
template <class _Sndr, class _Rcvr>
concept __has_member_connect = requires(_Sndr&& __sndr, _Rcvr&& __rcvr) {
  execution::transform_sender(std::forward<_Sndr>(__sndr), execution::get_env(__rcvr))
      .connect(std::forward<_Rcvr>(__rcvr));
};

template <class _Sndr, class _Rcvr>
concept __valid_connection =
    sender_in<_Sndr, env_of_t<_Rcvr>> && __receiver_of<_Rcvr, completion_signatures_of_t<_Sndr, env_of_t<_Rcvr>>>;

struct connect_t {
  template <class _Sndr, class _Rcvr>
    requires __has_member_connect<_Sndr, _Rcvr>
  _LIBCPP_HIDE_FROM_ABI static constexpr decltype(auto) operator()(_Sndr&& __sndr, _Rcvr&& __rcvr) noexcept(
      noexcept(execution::transform_sender(std::forward<_Sndr>(__sndr), execution::get_env(__rcvr))
                   .connect(std::forward<_Rcvr>(__rcvr)))) {
    static_assert(__valid_connection<_Sndr, _Rcvr>, "connect requires sender_in and receiver-of");
    using _Op = decltype(execution::transform_sender(std::forward<_Sndr>(__sndr), execution::get_env(__rcvr))
                             .connect(std::forward<_Rcvr>(__rcvr)));
    static_assert(operation_state<_Op>, "connect must return an operation_state");
    return execution::transform_sender(std::forward<_Sndr>(__sndr), execution::get_env(__rcvr))
        .connect(std::forward<_Rcvr>(__rcvr));
  }

  template <class _Sndr, class _Rcvr>
    requires(!__has_member_connect<_Sndr, _Rcvr>) && requires(_Sndr&& __sndr, _Rcvr&& __rcvr) {
      execution::__connect_awaitable(__connect_args{
          execution::transform_sender(std::forward<_Sndr>(__sndr), execution::get_env(__rcvr)),
          std::forward<_Rcvr>(__rcvr)});
    }
  _LIBCPP_HIDE_FROM_ABI static auto operator()(_Sndr&& __sndr, _Rcvr&& __rcvr) {
    static_assert(__valid_connection<_Sndr, _Rcvr>, "connect requires sender_in and receiver-of");
    return execution::__connect_awaitable(__connect_args{
        execution::transform_sender(std::forward<_Sndr>(__sndr), execution::get_env(__rcvr)),
        std::forward<_Rcvr>(__rcvr)});
  }
};

inline constexpr connect_t connect{};

template <class _Sndr, class _Rcvr>
using connect_result_t = decltype(execution::connect(std::declval<_Sndr>(), std::declval<_Rcvr>()));

// [exec.snd.concepts]
template <class _Sndr, class _Rcvr>
concept __sender_to = __valid_connection<_Sndr, _Rcvr> && requires(_Sndr&& __sndr, _Rcvr&& __rcvr) {
  execution::connect(std::forward<_Sndr>(__sndr), std::forward<_Rcvr>(__rcvr));
};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___EXECUTION_CONNECT_H
