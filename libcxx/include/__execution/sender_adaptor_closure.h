// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_SENDER_ADAPTOR_CLOSURE_H
#define _LIBCPP___EXECUTION_SENDER_ADAPTOR_CLOSURE_H

#include <__concepts/same_as.h>
#include <__config>
#include <__execution/class_type.h>
#include <__execution/product_type.h>
#include <__execution/sender.h>
#include <__type_traits/decay.h>
#include <__type_traits/is_constructible.h>
#include <__type_traits/is_nothrow_constructible.h>
#include <__type_traits/remove_cvref.h>
#include <__utility/declval.h>
#include <__utility/forward.h>
#include <__utility/forward_like.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.adapt.obj]
template <__class_type _Derived>
struct _LIBCPP_NO_SPECIALIZATIONS sender_adaptor_closure;

template <class _Tp>
_Tp* __derived_from_sender_adaptor_closure(sender_adaptor_closure<_Tp>*);

// Deduction rejects bases with different specializations. The pointer
// conversion also checks that the base is public and unambiguous.
template <class _Tp>
concept __sender_adaptor_closure = requires(_Tp* __ptr) {
  { execution::__derived_from_sender_adaptor_closure(__ptr) } -> same_as<_Tp*>;
} && (!sender<_Tp>);

template <class _Closure, class _Derived>
concept __closure_for = same_as<remove_cvref_t<_Closure>, _Derived> && __sender_adaptor_closure<_Derived>;

template <class _First, class _Second>
struct __composed_sender_adaptor : sender_adaptor_closure<__composed_sender_adaptor<_First, _Second>> {
  _LIBCPP_NO_UNIQUE_ADDRESS _Second __second_;
  _LIBCPP_NO_UNIQUE_ADDRESS _First __first_;

  template <class _Left, class _Right>
  _LIBCPP_HIDE_FROM_ABI constexpr __composed_sender_adaptor(_Left&& __left, _Right&& __right) noexcept(
      is_nothrow_constructible_v<_Second, _Right> && is_nothrow_constructible_v<_First, _Left>)
      : __second_(std::forward<_Right>(__right)), __first_(std::forward<_Left>(__left)) {}

  template <class _Self, class _Arg>
  _LIBCPP_HIDE_FROM_ABI constexpr auto operator()(this _Self&& __self, _Arg&& __arg) noexcept(
      noexcept(std::forward<_Self>(__self).__second_(std::forward<_Self>(__self).__first_(std::forward<_Arg>(__arg)))))
      -> decltype(std::forward<_Self>(__self).__second_(
          std::forward<_Self>(__self).__first_(std::forward<_Arg>(__arg)))) {
    return std::forward<_Self>(__self).__second_(std::forward<_Self>(__self).__first_(std::forward<_Arg>(__arg)));
  }
};

template <__class_type _Derived>
struct sender_adaptor_closure {
  template <class _Sndr, __closure_for<_Derived> _Closure>
    requires sender<_Sndr> && requires(_Sndr&& __sndr, _Closure&& __closure) {
      { std::forward<_Closure>(__closure)(std::forward<_Sndr>(__sndr)) } -> sender;
    }
  _LIBCPP_HIDE_FROM_ABI friend constexpr decltype(auto)
  operator|(_Sndr&& __sndr,
            _Closure&& __closure) noexcept(noexcept(std::forward<_Closure>(__closure)(std::forward<_Sndr>(__sndr)))) {
    return std::forward<_Closure>(__closure)(std::forward<_Sndr>(__sndr));
  }

  template <class _Left, __closure_for<_Derived> _Right>
    requires __sender_adaptor_closure<remove_cvref_t<_Left>> && is_constructible_v<decay_t<_Left>, _Left> &&
             is_constructible_v<_Derived, _Right>
  _LIBCPP_HIDE_FROM_ABI friend constexpr auto operator|(_Left&& __left, _Right&& __right) noexcept(
      is_nothrow_constructible_v<decay_t<_Left>, _Left> && is_nothrow_constructible_v<_Derived, _Right>) {
    return __composed_sender_adaptor<decay_t<_Left>, _Derived>(
        std::forward<_Left>(__left), std::forward<_Right>(__right));
  }
};

// The adaptor is a stateless customization point object. Forward its bound
// arguments with the cvref qualifications of the closure.
template <class _Tag, class... _Args>
struct __bound_sender_adaptor : sender_adaptor_closure<__bound_sender_adaptor<_Tag, _Args...>> {
  __product_type<_Args...> __args_;

  template <class _Self, sender _Sndr>
    requires requires(_Sndr&& __sndr, _Args&... __args) {
      _Tag()(std::forward<_Sndr>(__sndr), std::forward_like<_Self>(__args)...);
    }
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) operator()(this _Self&& __self, _Sndr&& __sndr) noexcept(
      noexcept(_Tag()(std::forward<_Sndr>(__sndr), std::forward_like<_Self>(std::declval<_Args&>())...))) {
    auto& [... __args] = __self.__args_;
    return _Tag()(std::forward<_Sndr>(__sndr), std::forward_like<_Self>(__args)...);
  }
};

template <class _Tag, class... _Args>
  requires(is_constructible_v<decay_t<_Args>, _Args> && ...)
_LIBCPP_HIDE_FROM_ABI constexpr auto
__bind_sender(_Args&&... __args) noexcept((is_nothrow_constructible_v<decay_t<_Args>, _Args> && ...)) {
  return __bound_sender_adaptor<_Tag, decay_t<_Args>...>{{}, {{{auto(std::forward<_Args>(__args))}...}}};
}

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

#endif // _LIBCPP___EXECUTION_SENDER_ADAPTOR_CLOSURE_H
