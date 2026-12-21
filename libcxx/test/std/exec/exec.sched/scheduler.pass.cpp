//===----------------------------------------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// UNSUPPORTED: libcpp-has-no-experimental-execution
// REQUIRES: std-at-least-c++26

// [exec.sched], [exec.schedule], [exec.get.fwd.progress]

#include <cassert>
#include <concepts>
#include <execution>
#include <utility>

namespace ex = std::execution;

struct Sender {
  using sender_concept = ex::sender_tag;
  int resource;
  template <class, class...>
  static consteval auto get_completion_signatures() {
    return ex::completion_signatures<ex::set_value_t()>{};
  }
};

struct DerivedTag : ex::scheduler_tag {};

struct Scheduler {
  using scheduler_concept = DerivedTag;
  Sender sndr;

  constexpr Sender& schedule() & noexcept { return sndr; }
  constexpr Sender schedule() const& { return sndr; }
  constexpr Sender schedule() && noexcept { return {sndr.resource + 1}; }

  constexpr auto query(ex::get_forward_progress_guarantee_t) const noexcept {
    return ex::forward_progress_guarantee::parallel;
  }
  friend constexpr bool operator==(Scheduler a, Scheduler b) noexcept { return a.sndr.resource == b.sndr.resource; }
};

template <class T>
concept HasScheduleResult = requires { typename ex::schedule_result_t<T>; };

static_assert(ex::scheduler<Scheduler>);
static_assert(ex::scheduler<Scheduler&>);
static_assert(ex::scheduler<const Scheduler&>);
static_assert(std::same_as<ex::schedule_result_t<Scheduler&>, Sender&>);
static_assert(std::same_as<ex::schedule_result_t<Scheduler>, Sender>);
static_assert(ex::sender_in<ex::schedule_result_t<Scheduler>>);

struct NoTag : Scheduler {
  using scheduler_concept = int;
};
struct NoSchedule : Scheduler {
  void schedule() = delete;
};
struct NoProgress : Scheduler {
  void query() = delete;
};
struct BadProgress : Scheduler {
  int query(ex::get_forward_progress_guarantee_t) const noexcept;
};
struct NoEquality : Scheduler {
  bool operator==(const NoEquality&) const = delete;
};
struct NoCopy : Scheduler {
  NoCopy(const NoCopy&) = delete;
};
struct MutableOnly : Scheduler {
  ex::forward_progress_guarantee query(ex::get_forward_progress_guarantee_t) noexcept;
};
struct RvalueOnly : Scheduler {
  Sender schedule() && noexcept;
};
struct LvalueOnly : Scheduler {
  Sender schedule() & noexcept;
};

static_assert(!ex::scheduler<int>);
static_assert(!ex::scheduler<void>);
static_assert(!ex::scheduler<NoTag>);
static_assert(!ex::scheduler<NoSchedule>);
static_assert(!ex::scheduler<NoProgress>);
static_assert(!ex::scheduler<BadProgress>);
static_assert(!ex::scheduler<NoEquality>);
static_assert(!ex::scheduler<NoCopy>);
static_assert(!ex::scheduler<MutableOnly>);
static_assert(!ex::scheduler<RvalueOnly>);
static_assert(!ex::scheduler<LvalueOnly>);
static_assert(ex::scheduler<LvalueOnly&>);
static_assert(!HasScheduleResult<NoTag>);
static_assert(!std::invocable<ex::schedule_t, NoSchedule>);
static_assert(std::invocable<ex::schedule_t, NoTag>);
static_assert(!std::invocable<ex::get_forward_progress_guarantee_t, NoTag>);

constexpr bool test() {
  Scheduler sch{{43}};
  static_assert(noexcept(ex::schedule(sch)));
  static_assert(!noexcept(ex::schedule(std::as_const(sch))));
  static_assert(noexcept(ex::get_forward_progress_guarantee(sch)));
  assert(ex::get_forward_progress_guarantee(sch) == ex::forward_progress_guarantee::parallel);
  assert(&ex::schedule(sch) == &sch.sndr);
  assert(ex::schedule(std::as_const(sch)).resource == 43);
  assert(ex::schedule(std::move(sch)).resource == 44);
  return true;
}

int main(int, char**) {
  assert(test());
  static_assert(test());
  return 0;
}
