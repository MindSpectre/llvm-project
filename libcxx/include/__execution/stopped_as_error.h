// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_STOPPED_AS_ERROR_H
#define _LIBCPP___EXECUTION_STOPPED_AS_ERROR_H

#include <__concepts/same_as.h>
#include <__config>
#include <__execution/basic_sender.h>
#include <__execution/completion_functions.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/just.h>
#include <__execution/let.h>
#include <__execution/sender.h>
#include <__execution/sender_adaptor_closure.h>
#include <__type_traits/decay.h>
#include <__type_traits/is_nothrow_constructible.h>
#include <__type_traits/remove_cvref.h>
#include <__utility/forward.h>
#include <__utility/forward_like.h>
#include <__utility/move.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.stopped.err]
template <class _Error>
struct __just_stopped_error {
  _Error __err_;

  _LIBCPP_HIDE_FROM_ABI constexpr auto operator()() noexcept(is_nothrow_move_constructible_v<_Error>) {
    return execution::just_error(std::move(__err_));
  }
};

struct stopped_as_error_t {
  template <sender _Sndr, __movable_value _Error>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Sndr&& __sndr, _Error&& __err) {
    return execution::__make_sender(stopped_as_error_t(), std::forward<_Error>(__err), std::forward<_Sndr>(__sndr));
  }

  template <class _Error>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Error&& __err) noexcept(
      noexcept(execution::__bind_sender<stopped_as_error_t>(std::forward<_Error>(__err))))
      -> decltype(execution::__bind_sender<stopped_as_error_t>(std::forward<_Error>(__err))) {
    return execution::__bind_sender<stopped_as_error_t>(std::forward<_Error>(__err));
  }

  template <sender _Sndr>
    requires same_as<tag_of_t<_Sndr>, stopped_as_error_t> &&
             (__builtin_structured_binding_size(remove_cvref_t<_Sndr>) == 3)
  _LIBCPP_HIDE_FROM_ABI static constexpr auto transform_sender(set_value_t, _Sndr&& __sndr, const auto&) {
    auto&& [__tag, __err, __child] = std::forward<_Sndr>(__sndr);
    using _Error                   = decay_t<decltype(__err)>;
    return execution::let_stopped(
        std::forward_like<_Sndr>(__child), __just_stopped_error<_Error>{auto(std::forward_like<_Sndr>(__err))});
  }
};

inline constexpr stopped_as_error_t stopped_as_error{};

template <class _Error, class _Child>
  requires requires { typename __signature_query<_Child>::type; }
struct __signature_query<__basic_sender<stopped_as_error_t, _Error, _Child>> : __signature_query<_Child> {};

template <>
struct __impls_for<stopped_as_error_t> : __default_impls {
  static constexpr auto __get_attrs = []<class _Error, class _Child>(const _Error&, const _Child& __child) noexcept {
    return __let_attrs<set_stopped_t, _Child, __just_stopped_error<_Error>>{{execution::get_env(__child)}};
  };

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __get_completion_signatures() {
    // The transformation makes a new let_stopped sender even for an lvalue.
    using _Child = remove_cvref_t<__child_type<_Sndr>>;
    using _Query = __signature_query<_Child>;
    using _Fn    = __just_stopped_error<remove_cvref_t<__data_type<_Sndr>>>;
    // A schedule sender's stop dependency disappears when cancellation
    // reports an error the child can already send without cancellation.
    if constexpr (sizeof...(_Envs) == 0 && requires { typename _Query::__stoppable_env; }) {
      if constexpr (requires {
                      requires same_as<completion_signatures_of_t<_Sndr, env<>>,
                                       completion_signatures_of_t<_Sndr, typename _Query::__stoppable_env>>;
                    })
        return execution::get_completion_signatures<_Sndr, env<>>();
      else
        return execution::__signature_error<dependent_sender_error>();
    } else {
      return __let_map<set_stopped_t, _Child&&, _Fn, _Envs...>::template __signatures<void>();
    }
  }

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval void __check_types() {
    (void)__get_completion_signatures<_Sndr, _Envs...>();
  }
};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_STOPPED_AS_ERROR_H
