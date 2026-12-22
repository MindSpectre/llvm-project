// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_BASIC_SENDER_H
#define _LIBCPP___EXECUTION_BASIC_SENDER_H

#include <__concepts/constructible.h>
#include <__concepts/same_as.h>
#include <__concepts/semiregular.h>
#include <__config>
#include <__cstddef/size_t.h>
#include <__exception/exception.h>
#include <__execution/completion_functions.h>
#include <__execution/completion_signatures.h>
#include <__execution/connect.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/operation_state.h>
#include <__execution/product_type.h>
#include <__execution/receiver.h>
#include <__execution/sender.h>
#include <__execution/sender_env.h>
#include <__tuple/tuple_element.h>
#include <__tuple/tuple_size.h>
#include <__type_traits/decay.h>
#include <__type_traits/integral_constant.h>
#include <__type_traits/is_array.h>
#include <__type_traits/is_nothrow_constructible.h>
#include <__type_traits/remove_cvref.h>
#include <__type_traits/remove_reference.h>
#include <__utility/as_const.h>
#include <__utility/declval.h>
#include <__utility/forward.h>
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
template <class _Tag>
struct __impls_for;

template <template <class...> class _Template, class... _Args>
concept __valid_specialization = requires { typename _Template<_Args...>; };

template <class _Sndr>
using __data_type = decltype(std::declval<_Sndr>().template get<1>());

template <class _Sndr, size_t _Index = 0>
using __child_type = decltype(std::declval<_Sndr>().template get<_Index + 2>());

template <class _Sndr>
using __indices_for = typename remove_cvref_t<_Sndr>::__indices_for;

template <class _Sndr, class _Rcvr>
using __state_type =
    decay_t<decltype(__impls_for<tag_of_t<_Sndr>>::__get_state(std::declval<_Sndr>(), std::declval<_Rcvr&>()))>;

template <class _Index, class _Sndr, class _Rcvr>
using __env_type = decltype(__impls_for<tag_of_t<_Sndr>>::__get_env(
    _Index(), std::declval<__state_type<_Sndr, _Rcvr>&>(), std::declval<const _Rcvr&>()));

template <class _Sndr, class _Rcvr>
struct __basic_state {
  using _Impl  = __impls_for<tag_of_t<_Sndr>>;
  using _State = __state_type<_Sndr, _Rcvr>;

  _Rcvr __rcvr_;
  _State __state_;

  _LIBCPP_HIDE_FROM_ABI constexpr __basic_state(_Sndr&& __sndr, _Rcvr&& __rcvr) noexcept(
      is_nothrow_move_constructible_v<_Rcvr> &&
      noexcept(_State(_Impl::__get_state(std::forward<_Sndr>(__sndr), __rcvr_))))
      : __rcvr_(std::move(__rcvr)), __state_(_Impl::__get_state(std::forward<_Sndr>(__sndr), __rcvr_)) {}
};

template <class _Sndr, class _Rcvr, class _Index>
  requires __valid_specialization<__env_type, _Index, _Sndr, _Rcvr>
struct __basic_receiver {
  using receiver_concept = receiver_tag;
  using _Impl            = __impls_for<tag_of_t<_Sndr>>;
  __basic_state<_Sndr, _Rcvr>* __op_;

  template <class... _Args>
  _LIBCPP_HIDE_FROM_ABI constexpr void set_value(_Args&&... __args) && noexcept {
    _Impl::__complete(_Index(), __op_->__state_, __op_->__rcvr_, set_value_t(), std::forward<_Args>(__args)...);
  }

  template <class _Error>
  _LIBCPP_HIDE_FROM_ABI constexpr void set_error(_Error&& __err) && noexcept {
    _Impl::__complete(_Index(), __op_->__state_, __op_->__rcvr_, set_error_t(), std::forward<_Error>(__err));
  }

  _LIBCPP_HIDE_FROM_ABI constexpr void set_stopped() && noexcept {
    _Impl::__complete(_Index(), __op_->__state_, __op_->__rcvr_, set_stopped_t());
  }

  _LIBCPP_HIDE_FROM_ABI constexpr auto get_env() const noexcept -> __env_type<_Index, _Sndr, _Rcvr> {
    return _Impl::__get_env(_Index(), __op_->__state_, std::as_const(__op_->__rcvr_));
  }
};

template <class _Sndr, class _Rcvr, size_t _Index>
using __child_receiver = __basic_receiver<_Sndr, _Rcvr, integral_constant<size_t, _Index>>;

template <class _Sndr, class _Rcvr, size_t... _Is>
_LIBCPP_HIDE_FROM_ABI constexpr auto
__connect_all(__basic_state<_Sndr, _Rcvr>* __op, _Sndr&& __sndr, index_sequence<_Is...>) noexcept(
    (noexcept(execution::connect(std::forward<_Sndr>(__sndr).template get<_Is + 2>(),
                                 __child_receiver<_Sndr, _Rcvr, _Is>{__op})) &&
     ...)) -> __product_type<connect_result_t<__child_type<_Sndr, _Is>, __child_receiver<_Sndr, _Rcvr, _Is>>...> {
  return {{{execution::connect(
      std::forward<_Sndr>(__sndr).template get<_Is + 2>(), __child_receiver<_Sndr, _Rcvr, _Is>{__op})}...}};
}

template <class _Sndr, class _Rcvr>
using __connect_all_result = decltype(execution::__connect_all(
    std::declval<__basic_state<_Sndr, _Rcvr>*>(), std::declval<_Sndr>(), __indices_for<_Sndr>()));

template <class _Sndr, class _Rcvr>
  requires __valid_specialization<__state_type, _Sndr, _Rcvr> &&
           __valid_specialization<__connect_all_result, _Sndr, _Rcvr>
struct __basic_operation : __basic_state<_Sndr, _Rcvr> {
  using operation_state_concept = operation_state_tag;
  using _Base                   = __basic_state<_Sndr, _Rcvr>;

  __connect_all_result<_Sndr, _Rcvr> __inner_ops_;

  // The child receivers point at the base subobject, even for movable child operations.
  __basic_operation(const __basic_operation&)            = delete;
  __basic_operation& operator=(const __basic_operation&) = delete;

  _LIBCPP_HIDE_FROM_ABI constexpr __basic_operation(_Sndr&& __sndr, _Rcvr&& __rcvr) noexcept(
      is_nothrow_constructible_v<_Base, _Sndr, _Rcvr> &&
      noexcept(execution::__connect_all(this, std::forward<_Sndr>(__sndr), __indices_for<_Sndr>())))
      : _Base(std::forward<_Sndr>(__sndr), std::move(__rcvr)),
        __inner_ops_(execution::__connect_all(this, std::forward<_Sndr>(__sndr), __indices_for<_Sndr>())) {}

  _LIBCPP_HIDE_FROM_ABI constexpr void start() & noexcept {
    auto& [... __ops] = __inner_ops_;
    __impls_for<tag_of_t<_Sndr>>::__start(this->__state_, this->__rcvr_, __ops...);
  }
};

struct __default_impls {
  static constexpr auto __get_attrs = [](const auto&, const auto&... __child) noexcept {
    if constexpr (sizeof...(__child) == 1)
      return __fwd_env_t<decltype(execution::get_env(__child...))>{execution::get_env(__child...)};
    else
      return env<>{};
  };

  static constexpr auto __get_env = [](auto, auto&, const auto& __rcvr) noexcept {
    return __fwd_env_t<env_of_t<decltype(__rcvr)>>{execution::get_env(__rcvr)};
  };

  static constexpr auto __get_state =
      []<class _Sndr>(_Sndr&& __sndr, auto& __rcvr) noexcept(noexcept(execution::__allocator_aware_forward(
          std::forward<_Sndr>(__sndr).template get<1>(), __rcvr))) -> decltype(auto) {
    return execution::__allocator_aware_forward(std::forward<_Sndr>(__sndr).template get<1>(), __rcvr);
  };

  static constexpr auto __start = [](auto&, auto&, auto&... __ops) noexcept { (execution::start(__ops), ...); };

  static constexpr auto __complete =
      []<class _Index, class _Tag, class... _Args>(_Index, auto&, auto& __rcvr, _Tag, _Args&&... __args) noexcept
    requires requires { _Tag()(std::move(__rcvr), std::forward<_Args>(__args)...); }
  {
    static_assert(_Index::value == 0);
    _Tag()(std::move(__rcvr), std::forward<_Args>(__args)...);
  };

  static constexpr auto __connect = []<class _Sndr, class _Rcvr>(_Sndr&& __sndr, _Rcvr&& __rcvr) noexcept(
                                        is_nothrow_constructible_v<__basic_operation<_Sndr, _Rcvr>, _Sndr, _Rcvr>)
      -> __basic_operation<_Sndr, _Rcvr> { return {std::forward<_Sndr>(__sndr), std::move(__rcvr)}; };

  template <class _Sndr, class... _Env>
  _LIBCPP_HIDE_FROM_ABI static consteval void __check_types() {
    []<size_t... _Is>(index_sequence<_Is...>) {
      ((void)execution::get_completion_signatures<__child_type<_Sndr, _Is>, __fwd_env_t<_Env>...>(), ...);
    }(__indices_for<_Sndr>());
  }
};

template <class _Tag>
struct __impls_for : __default_impls {};

template <class _Tag, class _Data, class... _Child>
struct __basic_sender : __product_type<_Tag, _Data, _Child...> {
  using sender_concept = sender_tag;
  using __indices_for  = index_sequence_for<_Child...>;
  using _Impl          = __impls_for<_Tag>;

  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) get_env() const noexcept {
    auto& [__tag, __data, ... __child] = *this;
    return _Impl::__get_attrs(__data, __child...);
  }

  template <class _Self, receiver _Rcvr>
    requires same_as<remove_cvref_t<_Self>, __basic_sender>
  _LIBCPP_HIDE_FROM_ABI constexpr auto
  connect(this _Self&& __self,
          _Rcvr __rcvr) noexcept(noexcept(_Impl::__connect(std::forward<_Self>(__self), std::move(__rcvr))))
      -> decltype(_Impl::__connect(std::forward<_Self>(__self), std::move(__rcvr))) {
    return _Impl::__connect(std::forward<_Self>(__self), std::move(__rcvr));
  }

  // CHECK-TYPES uses env<> when the environment is omitted. The algorithm
  // still needs to distinguish this case from an explicit empty environment.
  template <class... _Envs>
  using __check_env = tuple_element_t<0, __product_type<_Envs..., env<>>>;

  // The set of potentially evaluated completions is specific to each algorithm.
  // Only instantiate its signature computation after validating the children.
  template <class _Self, class... _Envs>
    requires same_as<remove_cvref_t<_Self>, __basic_sender> && (sizeof...(_Envs) <= 1) && requires {
      _Impl::template __check_types<_Self, __check_env<_Envs...>>();
    }
  _LIBCPP_HIDE_FROM_ABI static consteval auto get_completion_signatures() {
    using _Env = __check_env<_Envs...>;
    _Impl::template __check_types<_Self, _Env>();
    if constexpr (!requires { typename bool_constant<(_Impl::template __check_types<_Self, _Env>(), true)>; })
      return completion_signatures<>{};
    else if constexpr (requires { _Impl::template __get_completion_signatures<_Self, _Envs...>(); })
      return _Impl::template __get_completion_signatures<_Self, _Envs...>();
    else if constexpr (sizeof...(_Envs) == 0)
      return execution::__signature_error<dependent_sender_error>();
    else
      return execution::__signature_error<exception>();
  }
};

struct __empty_data {};

template <class _Tp>
concept __movable_value =
    move_constructible<decay_t<_Tp>> && constructible_from<decay_t<_Tp>, _Tp> && (!is_array_v<remove_reference_t<_Tp>>);

template <class _Tag, class _Data = __empty_data, class... _Child>
_LIBCPP_HIDE_FROM_ABI constexpr auto __make_sender(_Tag __tag, _Data&& __data = {}, _Child&&... __child) {
  using _Sender = __basic_sender<_Tag, decay_t<_Data>, decay_t<_Child>...>;
  static_assert(semiregular<_Tag>);
  static_assert(__movable_value<_Data>);
  static_assert((sender<_Child> && ...));
  static_assert(sender_in<_Sender> || dependent_sender<_Sender>);
  return _Sender{{{{std::move(__tag)}, {auto(std::forward<_Data>(__data))}, {auto(std::forward<_Child>(__child))}...}}};
}

struct __not_a_sender {
  using sender_concept = sender_tag;

  template <class>
  _LIBCPP_HIDE_FROM_ABI static consteval auto get_completion_signatures() -> completion_signatures<> {
    return execution::__signature_error<exception>();
  }
};

} // namespace execution

template <class _Tag, class _Data, class... _Child>
struct tuple_size<execution::__basic_sender<_Tag, _Data, _Child...>>
    : integral_constant<size_t, 2 + sizeof...(_Child)> {};

template <size_t _Index, class _Tag, class _Data, class... _Child>
struct tuple_element<_Index, execution::__basic_sender<_Tag, _Data, _Child...>>
    : tuple_element<_Index, execution::__product_type<_Tag, _Data, _Child...>> {};

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_BASIC_SENDER_H
