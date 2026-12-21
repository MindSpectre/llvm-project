// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_DEFAULT_DOMAIN_H
#define _LIBCPP___EXECUTION_DEFAULT_DOMAIN_H

#include <__config>
#include <__execution/env.h>
#include <__execution/sender.h>
#include <__utility/declval.h>
#include <__utility/forward.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.domain.default]
template <class _Tag, class _Sndr, class _Env>
concept __has_tag_transform = requires(_Sndr&& __sndr, const _Env& __env) {
  tag_of_t<_Sndr>().transform_sender(_Tag(), std::forward<_Sndr>(__sndr), __env);
};

struct default_domain {
  template <class _Tag, sender _Sndr, __queryable _Env>
  _LIBCPP_HIDE_FROM_ABI static constexpr decltype(auto)
  transform_sender(_Tag, _Sndr&& __sndr, const _Env& __env) noexcept([] {
    if constexpr (__has_tag_transform<_Tag, _Sndr, _Env>)
      return noexcept(tag_of_t<_Sndr>().transform_sender(_Tag(), std::declval<_Sndr>(), std::declval<const _Env&>()));
    else
      return noexcept(static_cast<_Sndr>(std::declval<_Sndr>()));
  }()) {
    if constexpr (__has_tag_transform<_Tag, _Sndr, _Env>)
      return tag_of_t<_Sndr>().transform_sender(_Tag(), std::forward<_Sndr>(__sndr), __env);
    else
      return static_cast<_Sndr>(std::forward<_Sndr>(__sndr));
  }

  template <class _Tag, sender _Sndr, class... _Args>
    requires requires(_Sndr&& __sndr, _Args&&... __args) {
      _Tag().apply_sender(std::forward<_Sndr>(__sndr), std::forward<_Args>(__args)...);
    }
  _LIBCPP_HIDE_FROM_ABI static constexpr decltype(auto) apply_sender(_Tag, _Sndr&& __sndr, _Args&&... __args) noexcept(
      noexcept(_Tag().apply_sender(std::forward<_Sndr>(__sndr), std::forward<_Args>(__args)...))) {
    return _Tag().apply_sender(std::forward<_Sndr>(__sndr), std::forward<_Args>(__args)...);
  }
};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___EXECUTION_DEFAULT_DOMAIN_H
