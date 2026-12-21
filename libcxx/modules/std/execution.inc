// -*- C++ -*-
//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#ifdef _LIBCPP_ENABLE_EXPERIMENTAL
export namespace std {
  // [execpol.type], execution policy type trait
  using std::is_execution_policy;
  using std::is_execution_policy_v;
} // namespace std

export namespace std::execution {
  // [execpol.seq], sequenced execution policy
  using std::execution::sequenced_policy;

  // [execpol.par], parallel execution policy
  using std::execution::parallel_policy;

  // [execpol.parunseq], parallel and unsequenced execution policy
  using std::execution::parallel_unsequenced_policy;

  // [execpol.unseq], unsequenced execution policy
  using std::execution::unsequenced_policy;

  // [execpol.objects], execution policy objects
  using std::execution::par;
  using std::execution::par_unseq;
  using std::execution::seq;
  using std::execution::unseq;
} // namespace std::execution
#endif // _LIBCPP_ENABLE_EXPERIMENTAL

#if _LIBCPP_STD_VER >= 26 && _LIBCPP_HAS_EXPERIMENTAL_EXECUTION
export namespace std {
  // [exec.queries], queries
  using std::forwarding_query;
  using std::forwarding_query_t;
  using std::get_allocator;
  using std::get_allocator_t;
  using std::get_scheduler_allocator;
  using std::get_scheduler_allocator_t;
#  if _LIBCPP_HAS_THREADS
  using std::get_stop_token;
  using std::get_stop_token_t;
  using std::stop_token_of_t;
#  endif
} // namespace std

export namespace std::execution {
  // [exec.get.env], environment query
  using std::execution::env_of_t;
  using std::execution::get_env;
  using std::execution::get_env_t;

  // [exec.recv], receivers
  using std::execution::inlinable_receiver;
  using std::execution::receiver;
  using std::execution::receiver_tag;
  using std::execution::set_error;
  using std::execution::set_error_t;
  using std::execution::set_stopped;
  using std::execution::set_stopped_t;
  using std::execution::set_value;
  using std::execution::set_value_t;

  // [exec.opstate], operation states
  using std::execution::operation_state;
  using std::execution::operation_state_tag;
  using std::execution::start;
  using std::execution::start_t;

  // [exec.snd], senders
  using std::execution::dependent_sender;
  using std::execution::enable_sender;
  using std::execution::error_types_of_t;
  using std::execution::sender;
  using std::execution::sender_in;
  using std::execution::sender_tag;
  using std::execution::sends_stopped;
  using std::execution::tag_of_t;
  using std::execution::value_types_of_t;

  // [exec.getcomplsigs], get completion signatures
  using std::execution::completion_signatures_of_t;
  using std::execution::get_completion_signatures;

  // [exec.cmplsig], completion signatures
  using std::execution::completion_signatures;
  using std::execution::dependent_sender_error;

  // [exec.prop], properties
  using std::execution::prop;

  // [exec.env], environments
  using std::execution::env;
} // namespace std::execution
#endif
