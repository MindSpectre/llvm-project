// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_PRODUCT_TYPE_H
#define _LIBCPP___EXECUTION_PRODUCT_TYPE_H

#include <__config>
#include <__cstddef/size_t.h>
#include <__execution/env.h>
#include <__execution/queries.h>
#include <__memory/uses_allocator_construction.h>
#include <__tuple/tuple_element.h>
#include <__tuple/tuple_size.h>
#include <__type_traits/integral_constant.h>
#include <__type_traits/is_nothrow_constructible.h>
#include <__type_traits/is_reference.h>
#include <__type_traits/remove_cvref.h>
#include <__utility/declval.h>
#include <__utility/forward.h>
#include <__utility/forward_like.h>
#include <__utility/integer_sequence.h>
#include <__utility/move.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.snd.expos]
// Use ordinary members in an aggregate. Operation states can be immovable,
// so each initializer must construct its element directly in place.
template <size_t, class _Tp>
struct __product_element {
  _Tp __value_;
};

template <class _Indices, class... _Ts>
struct __product_base;

template <size_t... _Is, class... _Ts>
struct __product_base<index_sequence<_Is...>, _Ts...> : __product_element<_Is, _Ts>... {
  template <size_t _Index, class _Self>
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) get(this _Self&& __self) noexcept {
    using _Type    = _Ts...[_Index];
    using _Element = __product_element<_Index, _Type>;
    // Reference members are lvalue expressions even on a moved product.
    // Restore the declared category then, keeping T& elements as aliases.
    if constexpr (is_lvalue_reference_v<_Self>)
      return (__self._Element::__value_);
    else
      return std::forward_like<_Type>(__self._Element::__value_);
  }

  template <class _Self, class _Fn>
  _LIBCPP_HIDE_FROM_ABI constexpr auto
  __apply(this _Self&& __self,
          _Fn&& __fn) noexcept(noexcept(std::forward<_Fn>(__fn)(std::forward<_Self>(__self).template get<_Is>()...)))
      -> decltype(std::forward<_Fn>(__fn)(std::forward<_Self>(__self).template get<_Is>()...)) {
    return std::forward<_Fn>(__fn)(std::forward<_Self>(__self).template get<_Is>()...);
  }
};

template <class... _Ts>
struct __product_type : __product_base<index_sequence_for<_Ts...>, _Ts...> {};

template <class... _Ts>
__product_type(_Ts...) -> __product_type<_Ts...>;

template <class _Fn>
  requires is_nothrow_move_constructible_v<_Fn> && requires { std::declval<_Fn>()(); }
struct __emplace_from {
  _Fn __fn_;
  using type = decltype(std::declval<_Fn>()());

  _LIBCPP_HIDE_FROM_ABI constexpr operator type() && noexcept(noexcept(std::move(__fn_)())) {
    return std::move(__fn_)();
  }

  _LIBCPP_HIDE_FROM_ABI constexpr type operator()() && noexcept(noexcept(std::move(__fn_)())) {
    return std::move(__fn_)();
  }
};

template <class _Tp>
inline constexpr bool __is_product = false;

template <class... _Ts>
inline constexpr bool __is_product<__product_type<_Ts...>> = true;

template <class _Tp, class _Context>
_LIBCPP_HIDE_FROM_ABI constexpr decltype(auto)
__allocator_aware_forward(_Tp&& __obj, _Context&& __context) noexcept(!requires {
  std::get_allocator(execution::get_env(__context));
}) {
  using _Type = remove_cvref_t<_Tp>;
  if constexpr (!requires { std::get_allocator(execution::get_env(__context)); }) {
    return std::forward<_Tp>(__obj);
  } else if constexpr (__is_product<_Type>) {
    // An allocator returned by reference can belong to a temporary environment.
    const auto& __env   = execution::get_env(__context);
    const auto& __alloc = std::get_allocator(__env);
    return [&]<size_t... _Is>(index_sequence<_Is...>) {
      return _Type{{{std::make_obj_using_allocator<tuple_element_t<_Is, _Type>>(
          __alloc, std::forward<_Tp>(__obj).template get<_Is>())}...}};
    }(make_index_sequence<tuple_size_v<_Type>>());
  } else {
    return std::make_obj_using_allocator<_Type>(
        std::get_allocator(execution::get_env(__context)), std::forward<_Tp>(__obj));
  }
}

} // namespace execution

template <class... _Ts>
struct tuple_size<execution::__product_type<_Ts...>> : integral_constant<size_t, sizeof...(_Ts)> {};

template <size_t _Index, class... _Ts>
struct tuple_element<_Index, execution::__product_type<_Ts...>> {
  using type = _Ts...[_Index];
};

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_PRODUCT_TYPE_H
