// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifndef _LIBCPP___EXECUTION_WHEN_ALL_H
#define _LIBCPP___EXECUTION_WHEN_ALL_H

#include <__atomic/atomic.h>
#include <__concepts/same_as.h>
#include <__config>
#include <__cstddef/size_t.h>
#include <__exception/exception.h>
#include <__exception/exception_ptr.h>
#include <__exception/operations.h>
#include <__execution/basic_sender.h>
#include <__execution/completion_functions.h>
#include <__execution/completion_signatures.h>
#include <__execution/env.h>
#include <__execution/get_completion_signatures.h>
#include <__execution/operation_state.h>
#include <__execution/queries.h>
#include <__execution/scheduler_queries.h>
#include <__execution/sender.h>
#include <__execution/sender_env.h>
#include <__stop_token/concepts.h>
#include <__stop_token/inplace_stop_token.h>
#include <__thread/id.h>
#include <__type_traits/decay.h>
#include <__type_traits/integral_constant.h>
#include <__type_traits/is_constructible.h>
#include <__type_traits/is_nothrow_constructible.h>
#include <__type_traits/is_specialization.h>
#include <__type_traits/remove_cvref.h>
#include <__type_traits/type_identity.h>
#include <__utility/declval.h>
#include <__utility/forward.h>
#include <__utility/integer_sequence.h>
#include <__utility/move.h>
#include <optional>
#include <tuple>
#include <variant>

#if !defined(_LIBCPP_HAS_NO_PRAGMA_SYSTEM_HEADER)
#  pragma GCC system_header
#endif

_LIBCPP_PUSH_MACROS
#include <__undef_macros>

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION && _LIBCPP_HAS_THREADS

_LIBCPP_BEGIN_NAMESPACE_STD

namespace execution {

// [exec.when.all]
struct when_all_t;

struct __when_all_stop_env {
  inplace_stop_token __token_;

  _LIBCPP_HIDE_FROM_ABI constexpr inplace_stop_token query(get_stop_token_t) const noexcept { return __token_; }
};

template <class _Env>
using __when_all_env = __join_env<__when_all_stop_env, __fwd_env_t<_Env>>;

template <class _Child, class... _Envs>
_LIBCPP_HIDE_FROM_ABI consteval auto __when_all_child() {
  // Supplying our own stop token resolves a child whose only dependency is that query.
  if constexpr (sizeof...(_Envs) == 0 && requires {
                  requires same_as<typename __signature_query<remove_cvref_t<_Child>>::type, get_stop_token_t>;
                })
    return execution::get_completion_signatures<_Child, __when_all_env<env<>>>();
  else
    return execution::get_completion_signatures<_Child, __when_all_env<_Envs>...>();
}

template <class... _Ts>
struct __when_all_pack {
  template <class... _Us>
  _LIBCPP_HIDE_FROM_ABI consteval auto operator+(__when_all_pack<_Us...>) const {
    return __when_all_pack<_Ts..., _Us...>{};
  }
};

template <class _Sigs>
_LIBCPP_HIDE_FROM_ABI consteval bool __when_all_valid() {
  bool __valid = _Sigs::__count_of(set_value) < 2;
  _Sigs::__for_each([&]<class _Tag, class... _Args>(_Tag (*)(_Args...)) {
    __valid &= (is_constructible_v<decay_t<_Args>, _Args> && ...);
  });
  return __valid;
}

template <class _Tag, class... _Args>
_LIBCPP_HIDE_FROM_ABI consteval auto __when_all_failures(_Tag (*)(_Args...)) {
  if constexpr (same_as<_Tag, set_value_t>) {
    if constexpr ((is_nothrow_constructible_v<decay_t<_Args>, _Args> && ...))
      return completion_signatures<>{};
    else
      return completion_signatures<set_error_t(exception_ptr)>{};
  } else if constexpr ((is_nothrow_constructible_v<decay_t<_Args>, _Args> && ...))
    return completion_signatures<_Tag(decay_t<_Args>...)>{};
  else
    return completion_signatures<_Tag(decay_t<_Args>...), set_error_t(exception_ptr)>{};
}

template <class... _Sigs>
_LIBCPP_HIDE_FROM_ABI consteval auto __when_all_signatures(_Sigs... __sigs) {
  if constexpr (!(__when_all_valid<_Sigs>() && ...)) {
    return execution::__signature_error<exception>();
  } else {
    auto __values = [] {
      if constexpr (((_Sigs::__count_of(set_value) != 0) && ...)) {
        return []<class... _Args>(__when_all_pack<_Args...>) {
          return completion_signatures<set_value_t(decay_t<_Args>...)>{};
        }((__gather_signatures<set_value_t, _Sigs, __when_all_pack, type_identity_t>{} + ...));
      } else
        return completion_signatures<>{};
    }();
    auto __failures = [](auto* __sig) { return execution::__when_all_failures(__sig); };
    return execution::__concat_signatures(__values, execution::__map_signatures(__sigs, __failures)...);
  }
}

template <size_t _Index, class _Child, class _Tag>
struct __when_all_source {
  template <class... _Envs>
  using __domain = decltype(execution::__compl_domain<_Tag>(
      std::declval<const _Child&>(), std::declval<__when_all_env<_Envs>>()...));

  template <class... _Envs>
  static constexpr bool __inline_completion = __completes_inline<_Child, _Tag, __when_all_env<_Envs>...>;
};

template <class... _Children>
struct __when_all_attrs {
  using _Last = _Children...[sizeof...(_Children) - 1];
  __fwd_env_t<env_of_t<_Last>> __attrs_;

  template <class _Query, class... _Args>
    requires(sizeof...(_Children) == 1) &&
            (!__is_specialization_v<remove_cvref_t<_Query>, get_completion_scheduler_t>) &&
            (!__is_specialization_v<remove_cvref_t<_Query>, get_completion_domain_t> ||
             same_as<remove_cvref_t<_Query>, get_completion_domain_t<>>) &&
            __accepts_query<decltype(__attrs_), _Query, _Args...>
  _LIBCPP_HIDE_FROM_ABI constexpr decltype(auto) query(_Query&& __query, _Args&&... __args) const
      noexcept(noexcept(__attrs_.query(std::forward<_Query>(__query), std::forward<_Args>(__args)...))) {
    return __attrs_.query(std::forward<_Query>(__query), std::forward<_Args>(__args)...);
  }

  template <class _Child, class... _Envs>
    requires requires { typename bool_constant<(void(execution::__when_all_child<_Child&&, _Envs...>()), true)>; }
  using __sigs = decltype(execution::__when_all_child<_Child&&, _Envs...>());

  template <class _Tag, class _Sigs>
  static constexpr bool __can_fail =
      decltype(execution::__map_signatures(_Sigs(), [](auto* __sig) {
        return execution::__when_all_failures(__sig);
      }))::__count_of(_Tag()) != 0;

  // Only the last arrival signals the receiver. A child that completes
  // inline before the last child starts cannot be the last arrival.
  // A query can retry without an environment. An unavailable signature
  // set must not be treated as an empty one in that case.
  template <__completion_tag _Tag, class... _Envs>
    requires(sizeof...(_Envs) <= 1) && (requires { typename __sigs<_Children, _Envs...>; } && ...)
  _LIBCPP_HIDE_FROM_ABI static consteval auto __sources() {
    auto __collect = []<size_t _Index, class _Child, class... _Sigs>(completion_signatures<_Sigs...>) {
      auto __select = []<class _Sig>(_Sig* __sig) {
        using _Channel        = typename __signature_traits<_Sig>::__tag;
        using _Source         = __when_all_source<_Index, _Child, _Channel>;
        constexpr bool __last = _Index + 1 == sizeof...(_Children);
        // For errors and stops, a different child may already have
        // selected the outcome before this channel delivers it.
        constexpr size_t __failures = (size_t{0} + ... + __can_fail<_Tag, __sigs<_Children, _Envs...>>);
        constexpr bool __other      = __failures > __can_fail<_Tag, __sigs<_Child, _Envs...>>;
        constexpr bool __possible   = [] {
          if constexpr (same_as<_Tag, set_value_t>)
            return same_as<_Channel, set_value_t> && ((__sigs<_Children, _Envs...>::__count_of(set_value) != 0) && ...);
          else if constexpr (same_as<_Tag, set_stopped_t>)
            return same_as<_Channel, set_stopped_t> || (__other && same_as<_Channel, set_value_t>);
          else
            return __other || decltype(execution::__when_all_failures(__sig))::__count_of(set_error) != 0;
        }();
        if constexpr (__possible && (__last || !_Source::template __inline_completion<_Envs...>))
          return __when_all_pack<_Source>{};
        else
          return __when_all_pack<>{};
      };
      // Several signatures can use one channel of the same child.
      return []<class... _Sources>(__when_all_pack<_Sources...>) {
        return __unique_types_t<__when_all_pack, _Sources...>{};
      }((__when_all_pack<>{} + ... + __select(static_cast<_Sigs*>(nullptr))));
    };
    return [&]<size_t... _Is>(index_sequence<_Is...>) {
      return (__collect.template operator()<_Is, _Children>(__sigs<_Children, _Envs...>{}) + ...);
    }(index_sequence_for<_Children...>{});
  }

  template <class _Tag, class... _Envs>
    requires requires { __sources<_Tag, _Envs...>(); }
  static constexpr bool __is_inline = []<class... _Sources>(__when_all_pack<_Sources...>) {
    return sizeof...(_Sources) != 0 && (_Sources::template __inline_completion<_Envs...> && ...);
  }(__sources<_Tag, _Envs...>());

  template <class... _Envs, class... _Sources>
    requires(sizeof...(_Sources) != 0)
  static auto __domains(__when_all_pack<_Sources...>)
      -> decltype(execution::__common_domain(typename _Sources::template __domain<_Envs...>()...));

  template <__completion_tag _Tag, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static constexpr auto query(get_completion_domain_t<_Tag>, _Envs&&...) noexcept
      -> decltype(__domains<_Envs...>(__sources<_Tag, _Envs...>())) {
    return {};
  }

  template <class _Tag>
  using __last_source = __when_all_source<sizeof...(_Children) - 1, _Last, _Tag>;

  // The run_loop schedule sender uses the same scheduler for all of
  // its channels. Keep the child index even for equal sender types.
  using _Attrs = remove_cvref_t<env_of_t<_Last>>;
  template <class _Source, class... _Others>
    requires(
        sizeof...(_Others) == 0 || requires { requires __signature_query<_Last>::__fixed_agent; } ||
        requires { requires same_as<typename _Attrs::__all_completions_on_self, _Attrs>; })
  static auto __single(__when_all_pack<__last_source<_Source>, __last_source<_Others>...>) -> _Source;

  template <__completion_tag _Tag, class... _Envs, class _Source = decltype(__single(__sources<_Tag, _Envs...>()))>
    requires requires(const __when_all_attrs& __self) {
      auto(execution::get_completion_scheduler<_Source>(
          __self.__attrs_.__env_, std::declval<__when_all_env<_Envs&&>>()...));
    }
  _LIBCPP_HIDE_FROM_ABI constexpr auto query(get_completion_scheduler_t<_Tag>, _Envs&&... __envs) const noexcept {
    // The operation provides a stoppable token. Materialize the scheduler
    // before the temporary child environment and its stop source expire.
    inplace_stop_source __source;
    return auto(execution::get_completion_scheduler<_Source>(
        __attrs_.__env_, __when_all_env<_Envs&&>{{__source.get_token()}, {std::forward<_Envs>(__envs)}}...));
  }
};

template <class _Rcvr, class... _Sigs>
struct __when_all_state {
  using _Completions = decltype(execution::__when_all_signatures(_Sigs()...));

  template <class... _Errors>
  using __errors = variant<__empty_data, _Errors...>;

  static constexpr bool __has_values = _Completions::__count_of(set_value) != 0;
  using _Values                      = decltype([] {
    if constexpr (__has_values)
      return tuple<__gather_signatures<set_value_t, _Sigs, __decayed_tuple, optional>...>{};
    else
      return tuple<>{};
  }());

  struct __on_stop_request {
    __when_all_state& __state_;
    _Rcvr& __rcvr_;

    _LIBCPP_HIDE_FROM_ABI void operator()() const noexcept { __state_.__request_stop(__rcvr_); }
  };

  enum class __disposition { __started, __error, __stopped };

  atomic<size_t> __count_{sizeof...(_Sigs)};
  inplace_stop_source __stop_src_;
  atomic<__disposition> __disp_{__disposition::__started};
  __gather_signatures<set_error_t, _Completions, type_identity_t, __errors> __errors_;
  _Values __values_;
  atomic<__thread_id> __requester_{__thread_id{}};
  bool __deferred_ = false;
  optional<stop_callback_for_t<stop_token_of_t<env_of_t<_Rcvr>>, __on_stop_request>> __on_stop_;

  _LIBCPP_HIDE_FROM_ABI void __request_stop(_Rcvr& __rcvr) noexcept {
    // A child callback may deliver the final completion synchronously.
    // Keep the embedded source alive until request_stop has returned.
    __requester_.store(this_thread::get_id());
    __stop_src_.request_stop();
    __requester_.store(__thread_id{});
    if (__deferred_)
      __finish(__rcvr);
  }

  _LIBCPP_HIDE_FROM_ABI void __arrive(_Rcvr& __rcvr) noexcept {
    if (--__count_ != 0)
      return;
    // On another thread, resetting the callback waits for it to finish.
    // Only a reentrant arrival needs to defer delivery on this thread.
    if (__requester_.load() == this_thread::get_id())
      __deferred_ = true;
    else
      __finish(__rcvr);
  }

  _LIBCPP_HIDE_FROM_ABI void __finish(_Rcvr& __rcvr) noexcept {
    __on_stop_.reset();
    switch (__disp_.load()) {
    case __disposition::__started:
      if constexpr (__has_values) {
        auto __tie = []<class... _Ts>(tuple<_Ts...>& __t) noexcept { return tuple<_Ts&...>(__t); };
        auto __set = [&](auto&... __args) noexcept { execution::set_value(std::move(__rcvr), std::move(__args)...); };
        auto& [... __opts] = __values_;
        std::apply(__set, std::tuple_cat(__tie(*__opts)...));
      }
      break;
    case __disposition::__error:
      std::visit(
          [&]<class _Error>(_Error& __error) noexcept {
            if constexpr (!same_as<_Error, __empty_data>)
              execution::set_error(std::move(__rcvr), std::move(__error));
          },
          __errors_);
      break;
    case __disposition::__stopped:
      if constexpr (_Completions::__count_of(set_stopped) != 0)
        execution::set_stopped(std::move(__rcvr));
      break;
    }
  }

  template <class _Error>
  _LIBCPP_HIDE_FROM_ABI void __set_error(_Error&& __error) noexcept {
    // The first error wins even if another child has already stopped.
    if (__disp_.exchange(__disposition::__error) == __disposition::__error)
      return;
    __stop_src_.request_stop();
#  if _LIBCPP_HAS_EXCEPTIONS
    if constexpr (!is_nothrow_constructible_v<decay_t<_Error>, _Error>) {
      try {
        __errors_.template emplace<decay_t<_Error>>(std::forward<_Error>(__error));
      } catch (...) {
        __errors_.template emplace<exception_ptr>(std::current_exception());
      }
    } else
#  endif
      __errors_.template emplace<decay_t<_Error>>(std::forward<_Error>(__error));
  }

  template <size_t _Index, class _Tag, class... _Args>
  _LIBCPP_HIDE_FROM_ABI void __complete(_Rcvr& __rcvr, _Tag, _Args&&... __args) noexcept {
    if constexpr (same_as<_Tag, set_error_t>) {
      __set_error(std::forward<_Args>(__args)...);
    } else if constexpr (same_as<_Tag, set_stopped_t>) {
      auto __expected = __disposition::__started;
      if (__disp_.compare_exchange_strong(__expected, __disposition::__stopped))
        __stop_src_.request_stop();
    } else if constexpr (__has_values) {
      if (__disp_.load() == __disposition::__started) {
        auto& __opt = std::get<_Index>(__values_);
#  if _LIBCPP_HAS_EXCEPTIONS
        if constexpr (!(is_nothrow_constructible_v<decay_t<_Args>, _Args> && ...)) {
          try {
            __opt.emplace(std::forward<_Args>(__args)...);
          } catch (...) {
            __set_error(std::current_exception());
          }
        } else
#  endif
          __opt.emplace(std::forward<_Args>(__args)...);
      }
    }
    __arrive(__rcvr);
  }
};

template <>
struct __impls_for<when_all_t> : __default_impls {
  static constexpr auto __get_attrs = []<class... _Children>(const auto&, const _Children&... __children) noexcept {
    return __when_all_attrs<_Children...>{{execution::get_env(__children...[sizeof...(_Children) - 1])}};
  };

  static constexpr auto __get_env = []<class _Rcvr>(auto, auto& __state, const _Rcvr& __rcvr) noexcept {
    return __when_all_env<env_of_t<_Rcvr>>{{__state.__stop_src_.get_token()}, {execution::get_env(__rcvr)}};
  };

  template <class _Sndr, class _Rcvr, size_t... _Is>
  static auto __state(index_sequence<_Is...>)
      -> __when_all_state<_Rcvr,
                          completion_signatures_of_t<__child_type<_Sndr, _Is>, __when_all_env<env_of_t<_Rcvr>>>...>;

  static constexpr auto __get_state = []<class _Sndr, class _Rcvr>(_Sndr&&, _Rcvr&) noexcept
      -> decltype(__state<_Sndr, _Rcvr>(__indices_for<_Sndr>())) { return {}; };

  static constexpr auto __start = []<class _State>(_State& __state, auto& __rcvr, auto&... __ops) noexcept {
    __state.__on_stop_.emplace(
        std::get_stop_token(execution::get_env(__rcvr)), typename _State::__on_stop_request{__state, __rcvr});
    (execution::start(__ops), ...);
  };

  static constexpr auto __complete = []<class _Index, class _Tag, class... _Args>(
                                         _Index, auto& __state, auto& __rcvr, _Tag, _Args&&... __args) noexcept {
    __state.template __complete<_Index::value>(__rcvr, _Tag(), std::forward<_Args>(__args)...);
  };

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval auto __get_completion_signatures() {
    return []<size_t... _Is>(index_sequence<_Is...>) {
      return execution::__when_all_signatures(execution::__when_all_child<__child_type<_Sndr, _Is>, _Envs...>()...);
    }(__indices_for<_Sndr>());
  }

  template <class _Sndr, class... _Envs>
  _LIBCPP_HIDE_FROM_ABI static consteval void __check_types() {
    (void)__get_completion_signatures<_Sndr, _Envs...>();
  }
};

struct when_all_t {
  template <sender... _Sndrs>
    requires(sizeof...(_Sndrs) != 0)
  _LIBCPP_HIDE_FROM_ABI static constexpr auto operator()(_Sndrs&&... __sndrs) {
    return execution::__make_sender(when_all_t{}, {}, std::forward<_Sndrs>(__sndrs)...);
  }
};

inline constexpr when_all_t when_all{};

} // namespace execution

_LIBCPP_END_NAMESPACE_STD

#endif // _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION && _LIBCPP_HAS_THREADS

_LIBCPP_POP_MACROS

#endif // _LIBCPP___EXECUTION_WHEN_ALL_H
