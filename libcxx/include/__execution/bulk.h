// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_BULK_H
#define _LIBCPP___EXECUTION_BULK_H

#include <__concepts/arithmetic.h>
#include <__concepts/constructible.h>
#include <__concepts/same_as.h>
#include <__config>
#include <__exception/exception.h>
#include <__exception/exception_ptr.h>
#include <__execution/basic_sender.h>
#include <__execution/completion_functions.h>
#include <__execution/completion_signatures.h>
#include <__execution/env.h>
#include <__execution/execution_policies.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/is_execution_policy.h>
#include <__execution/product_type.h>
#include <__execution/sender.h>
#include <__execution/sender_adaptor_closure.h>
#include <__execution/sender_env.h>
#include <__execution/then.h>
#include <__execution/try_eval.h>
#include <__type_traits/conditional.h>
#include <__type_traits/decay.h>
#include <__type_traits/invoke.h>
#include <__type_traits/is_nothrow_constructible.h>
#include <__type_traits/remove_cvref.h>
#include <__utility/declval.h>
#include <__utility/forward.h>
#include <__utility/move.h>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.bulk]
// The transformed bulk sender owns its function. The default unchunked
// implementation borrows the function already in its operation state.
template <class _Shape, class _Fn>
struct __bulk_range {
  _Fn __fn_;

  template <class... _Args>
  _LIBCPP_HIDE_FROM_ABI constexpr void
  operator()(this auto&& __self, _Shape __first, _Shape __last, _Args&&... __args) noexcept(
      noexcept(__self.__fn_(_Shape(__first), __args...)))
    requires requires { __self.__fn_(_Shape(__first), __args...); }
  {
    // bool is integral but has no increment operator.
    for (; __first < __last; __first = static_cast<_Shape>(__first + 1))
      (void)__self.__fn_(_Shape(__first), __args...);
  }
};

struct bulk_t;
struct bulk_chunked_t;

template <class _Algo>
struct __bulk_impls : __default_impls {
  _LIBCPP_HIDE_FROM_ABI static constexpr decltype(auto) __chunk_fn(auto& __state) noexcept {
    auto& [__policy, __shape, __fn] = __state;
    if constexpr (same_as<_Algo, bulk_chunked_t>)
      return (__fn);
    else
      return __bulk_range<decltype(__shape), decltype((__fn))>{__fn};
  }

  template <class _Data>
  struct __signatures {
    using _Shape = remove_cvref_t<__data_type<_Data>>;
    using _Fn    = decltype(__chunk_fn(std::declval<_Data&>()));

    template <class _Tag, class... _Args>
    _LIBCPP_HIDE_FROM_ABI static consteval auto operator()(_Tag (*)(_Args...)) {
      if constexpr (!same_as<_Tag, set_value_t>)
        return completion_signatures<_Tag(_Args...)>{};
      else if constexpr (!is_invocable_v<_Fn&, _Shape, _Shape, _Args&...>)
        return execution::__signature_error<exception>();
      else if constexpr (is_nothrow_invocable_v<_Fn&, _Shape, _Shape, _Args&...>)
        return completion_signatures<set_value_t(_Args...)>{};
      else
        return completion_signatures<set_value_t(_Args...), set_error_t(exception_ptr)>{};
    }
  };

  static constexpr auto __get_attrs = []<class _Data, class _Child>(const _Data&, const _Child& __child) noexcept {
    return __mapped_attrs<_Child, __signatures<_Data>>{{execution::get_env(__child)}};
  };

  static constexpr auto __complete =
      []<class _Tag, class... _Args>(auto, auto& __state, auto& __rcvr, _Tag, _Args&&... __args) noexcept {
        if constexpr (same_as<_Tag, set_value_t>) {
          auto __shape = __state.template get<1>();
          using _Shape = decltype(__shape);
          execution::__try_eval(
              __rcvr, [&]() noexcept(noexcept(__chunk_fn(__state)(_Shape(0), _Shape(__shape), __args...))) {
                if (_Shape(0) < __shape)
                  (void)__chunk_fn(__state)(_Shape(0), _Shape(__shape), __args...);
                execution::set_value(std::move(__rcvr), std::forward<_Args>(__args)...);
              });
        } else {
          _Tag()(std::move(__rcvr), std::forward<_Args>(__args)...);
        }
      };

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __get_completion_signatures() {
    // Lowering bulk creates a new bulk_chunked sender that connects its
    // child as an rvalue even when the original bulk sender is an lvalue.
    using _Sender = _If<same_as<_Algo, bulk_t>, remove_cvref_t<_Sndr>, _Sndr>;
    return execution::__map_signatures(
        execution::get_completion_signatures<__child_type<_Sender>, __fwd_env_t<_Envs>...>(),
        __signatures<remove_cvref_t<__data_type<_Sender>>>{});
  }

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval void __check_types() {
    (void)__get_completion_signatures<_Sndr, _Envs...>();
  }
};

template <class _Fn>
concept __bulk_function = copy_constructible<decay_t<_Fn>> && constructible_from<decay_t<_Fn>, _Fn>;

template <class _Tag>
struct __bulk_adaptor {
  // Use the same representation for both the closure and the sender.
  // libc++'s execution policy objects are noncopyable.
  template <class _Policy>
  using __policy_type = _If<copy_constructible<_Policy>, _Policy, const _Policy&>;

  template <sender _Sndr, class _Policy, integral _Shape, __bulk_function _Fn>
    requires is_execution_policy_v<_Policy>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto
  operator()(_Sndr&& __sndr, const _Policy& __policy, _Shape __shape, _Fn&& __fn) {
    using _Data = __product_type<__policy_type<_Policy>, _Shape, decay_t<_Fn>>;
    return execution::__make_sender(
        _Tag(), _Data{{{__policy}, {__shape}, {auto(std::forward<_Fn>(__fn))}}}, std::forward<_Sndr>(__sndr));
  }

  template <class _Policy, integral _Shape, __bulk_function _Fn>
    requires is_execution_policy_v<_Policy>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(const _Policy& __policy, _Shape __shape, _Fn&& __fn) noexcept(
      is_nothrow_constructible_v<__policy_type<_Policy>, const _Policy&> &&
      is_nothrow_constructible_v<decay_t<_Fn>, _Fn>) {
    using _Bound = __bound_sender_adaptor<_Tag, __policy_type<_Policy>, _Shape, decay_t<_Fn>>;
    return _Bound{{}, {{{__policy}, {__shape}, {auto(std::forward<_Fn>(__fn))}}}};
  }
};

struct bulk_chunked_t : __bulk_adaptor<bulk_chunked_t> {};
struct bulk_unchunked_t : __bulk_adaptor<bulk_unchunked_t> {};

struct bulk_t : __bulk_adaptor<bulk_t> {
  template <sender _Sndr>
    requires same_as<tag_of_t<_Sndr>, bulk_t>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto transform_sender(set_value_t, _Sndr&& __sndr, const auto&) {
    auto [__tag, __data, __child]   = std::forward<_Sndr>(__sndr);
    auto& [__policy, __shape, __fn] = __data;
    using _Range                    = __bulk_range<decltype(__shape), decltype(__fn)>;
    return bulk_chunked_t()(std::move(__child), __policy, __shape, _Range{std::move(__fn)});
  }
};

template <>
struct __impls_for<bulk_chunked_t> : __bulk_impls<bulk_chunked_t> {};
template <>
struct __impls_for<bulk_unchunked_t> : __bulk_impls<bulk_unchunked_t> {};

// Queries before domain transformation see the same per-index invocation
// as bulk_unchunked.
template <>
struct __impls_for<bulk_t> : __bulk_impls<bulk_t> {};

template <class _Tag, class _Data, class _Child>
  requires(same_as<_Tag, bulk_t> || same_as<_Tag, bulk_chunked_t> || same_as<_Tag, bulk_unchunked_t>) && requires {
    typename __signature_query<_Child>::type;
  }
struct __signature_query<__basic_sender<_Tag, _Data, _Child>> : __signature_query<_Child> {};

inline constexpr bulk_t bulk{};
inline constexpr bulk_chunked_t bulk_chunked{};
inline constexpr bulk_unchunked_t bulk_unchunked{};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_BULK_H
