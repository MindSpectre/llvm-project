# libc++ P2300 step 5 review

From `4c22a5005fbe` to `fffaf7497098`, experimental C++26 `<execution>`
and `import std` gain six sender adaptors in `std::execution` and two
consumers in `std::this_thread`. The [pinned version synopsis](https://github.com/cplusplus/draft/blob/ab4b978e6fe44d3591758db789de9f3c59770f26/source/support.tex)
gives `202506L` for `__cpp_lib_senders`. Only the metadata changed for this macro.
The generator still marks the feature unimplemented and libc++ leaves the
macro undefined, including in experimental mode.

## Behavior and wording choices

The defaults follow the [pinned execution draft](https://github.com/cplusplus/draft/blob/ab4b978e6fe44d3591758db789de9f3c59770f26/source/exec.tex)
with the interpretations below. `unstoppable`, `when_all_with_variant` and
both waits require thread support in this implementation.

- `starts_on(s, child)` schedules the start of the child on `s`. The child
  can complete elsewhere.
- `on(s, child)` starts the child on `s` and returns to the receiver's start
  scheduler. `child | on(s, closure)` transfers to `s` for the closure's
  work and returns to the child's value completion scheduler.
- `unstoppable` supplies a `never_stop_token` to the child. A child that
  stops independently can still send `set_stopped`.
- `stopped_as_optional` requires one value signature with at least one
  argument. It sends the decayed value or tuple in an engaged optional,
  sends an empty optional on stop and forwards errors.
- `stopped_as_error(e)` maps stop to an error using a stored, decayed
  copy or move of `e`. Other completions pass through.
- `when_all_with_variant` applies `into_variant` to each child before
  `when_all`. Success delivers one variant per child in input order. An
  error or stop requests cancellation and the join waits for every child.
- [`sync_wait`](../../libcxx/include/__execution/sync_wait.h) drives a
  local `run_loop` on the waiting thread and exposes its scheduler for
  scheduling, start and delegation. It requires exactly one value
  signature. Success yields an optional of a decayed tuple. Stop leaves
  it empty. With exceptions enabled, the wait rethrows stored errors and
  failures to construct the tuple on the waiting thread. `set_error` is
  `noexcept`. A throw while initializing the by-value argument of
  `make_exception_ptr` terminates the process.
- [`sync_wait_with_variant`](../../libcxx/include/__execution/sync_wait_with_variant.h)
  checks `sender_in` on `into_variant(sndr)` and returns the single variant
  it delivers in an optional. For `just(42)` the result is
  `optional<variant<tuple<int>>>`. Applying the draft's default tuple and
  variant collectors to the adapted sender would add another layer.
  Using the original sender's signatures can give the wrong alternatives
  when the adaptor [copies an lvalue and connects the copy as an rvalue](../../libcxx/test/std/exec/exec.sync.wait.var/sync_wait_with_variant.pass.cpp).
  The result alias in `[exec.sync.wait.var]` needs wording review.

The pinned draft specifies `get_start_scheduler` and `get_domain` for
`SCHED-ENV(s)`. libc++ also answers `query(get_scheduler)` with a copy of
`s`. This affects `let_value` continuations with a known completion scheduler,
including the child of `starts_on`. The child can read the scheduler with
`read_env(get_scheduler)`, while `get_delegation_scheduler` still comes
from the outer receiver. Inline senders keep the draft's `get_scheduler(env)`
lookup. With `sync_wait` on a third thread, an inline child started on A
can therefore run an `on` closure on B and resume on A.

Both waits dispatch through `apply_sender` with the original sender and
require the exact result type. If the value completion domain query is
unavailable, this draft uses `default_domain`. The default variant wait
calls `sync_wait(into_variant(sndr))`, so the adapted sender must have a
value signature. `just()` supplies one with zero arguments.
`just_stopped()` and `just_error(e)` supply none and fail both default
waits. A sender without a value signature can supply its own domain to
handle the variant wait.

Signature inference without an environment remains conservative. The stop
conversions compare stoppable and non-stoppable signatures only for known
stop dependencies. `continues_on` can leave an rvalue dependent when an
lvalue form needs an environment. An explicit environment resolves the
requested form. Multiple completion paths expose a common scheduler only
when the implementation can establish that they use the same agent.
The [earlier diagnostic and awaiter limitations](2026-12-21-libcxx-p2300-step2-checkpoint.md#open-review-points)
remain. Without full constexpr exception support, malformed signatures can
look environment-dependent until `sender_in` rejects the query.

## Verification

Linux x86-64, Release, ABI v1, pthreads, hardening off. Clang 22.1.8 and
GCC 16.2.1 used the same installed libc++ headers. No lit tests failed.

| Clang selection | Passed | Unsupported |
| --- | ---: | ---: |
| Experimental C++26, thread and execution suites, version tests, `std` and module map | 464 | 13 |
| Execution suites and standard stop-token tests with Clang modules | 115 | 0 |
| Same selection with exceptions disabled | 114 | 1 |
| Same selection in experimental C++23 or ordinary C++26, each | 32 | 83 |
| Execution suites in a separate build without threads | 59 | 20 |
| Selected header integration checks | 9 | 0 |

The [termination test](../../libcxx/test/std/exec/exec.sync.wait/terminate.pass.cpp)
requires exceptions. Both compilers parsed 64 positive header-based
execution tests. Each also checked 46 standalone `__execution` headers
with exceptions disabled. All 32 checks of `<execution>` and `<version>` on
both compilers confirmed the macro was absent across C++23 and C++26,
experimental mode and exception settings. The C++26 `<execution>` include
trace matched both the C++26 and C++29 snapshots. C++29 was not run
independently.

Seven supplemental clients ran on both compilers with exceptions on and
off, passed Clang ASan and UBSan together and compiled with `import std`
in Clang syntax checks. Six also passed separate TSan runs. Cases included
both forms of `on`, cancellation before start, error rethrow, delegation,
move-only values and 30 joins on independent loops where the receiver
destroyed the operation during completion.

## Reproducing the checks

Set `after` to an absolute build directory for the tested revision
`fffaf7497098` or a later revision containing both the wait-state visibility
fix and the scheduler environment correction. Set `before` to a matching
build at `4c22a5005fbe`. Run in Bash from the source root of the revision
selected for `after`.

```bash
cmake -S runtimes -B "$after" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DLLVM_ENABLE_RUNTIMES='libcxx;libcxxabi;libunwind' -DLIBCXX_TEST_PARAMS=std=c++26
cmake --build "$after" --target cxx-test-depends
lit="$after/bin/llvm-lit"
"$lit" -sv --param std=c++26 \
  libcxx/test/{std,libcxx}/{thread,exec} \
  libcxx/test/std/language.support/support.limits/support.limits.general/{execution,stop_token,version}.version.compile.pass.cpp \
  libcxx/test/std/modules/std.pass.cpp libcxx/test/libcxx/headers_in_modulemap.sh.py
tests=(libcxx/test/{std,libcxx}/exec libcxx/test/std/thread/thread.stoptoken)
for opt in enable_modules=clang enable_exceptions=false enable_experimental=false; do
  "$lit" -sv --param std=c++26 --param "$opt" "${tests[@]}"
done
"$lit" -sv --param std=c++23 --param enable_experimental=true "${tests[@]}"
for b in "$before" "$after"; do
  nm -D --defined-only --format=posix "$b/lib/libc++.so.1" |
    cut -d' ' -f1-2 | sort > "$b/exports"
done
diff -u "$before/exports" "$after/exports"
```

For the threadless run, configure a separate build with
`LIBCXX_ENABLE_THREADS`, `LIBCXXABI_ENABLE_THREADS` and
`LIBUNWIND_ENABLE_THREADS` set to `OFF`. Build `cxx-test-depends` there
and run its `llvm-lit` on `libcxx/test/{std,libcxx}/exec` in C++26.

## ABI observations

All 1,976 defined dynamic symbol name/type pairs in `libc++.so.1` matched
the baseline. The probe below gave the same sizes and alignments in bytes
on both compilers.

| Type | Size/alignment |
| --- | ---: |
| `run_loop` scheduler | 8/8 |
| `just(40) \| then(add{2})` | 16/4 |
| That sender wrapped in `starts_on` or `on` | 32/8 |
| `sync_wait` result, `optional<tuple<int>>` | 8/4 |
| `sync_wait_t`, `sync_wait_with_variant_t` | 1/1 each |

All four Clang/GCC pairings returned 42, 43 and 44. The caller caught
`-1` thrown on the worker. A separate check verified that work ran on the
worker and the next continuation ran on the caller. These checks also
passed with the provider built as a shared object at `-O0` and `-O2` and
the client built at `-O2`.

At `c8cf6a9de833`, both providers exported weak definitions of the implicit
`__sync_wait_state` constructor and destructor at `-O0`. GCC also exported
a `std::addressof` specialization for that state. At `-O2` only Clang
exposed the state, through its destructor. With `_LIBCPP_HIDDEN` on the
private state, neither compiler exports a symbol naming it at either level.
Both still export `build` and `consume` with the same mangled names.
These signatures expose the private scheduler and nested sender types
and depend on the headers and configuration. There is no ABI guarantee.

Save as `probe.cpp` and run the commands in its directory. To reproduce
the earlier exports, repeat with `after` set to a build at `c8cf6a9de833`.
The final symbol check should fail there.

```cpp
#include <cassert>
#include <cstdio>
#include <execution>
#include <optional>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

namespace ex = std::execution;
namespace th = std::this_thread;
struct add {
  int x;
  int operator()(int n) && {
    if (n < 0)
      throw n;
    return n + x;
  }
};
using sch = decltype(std::declval<ex::run_loop&>().get_scheduler());
using input = decltype(ex::just(40) | ex::then(add{2}));
using launch = decltype(ex::starts_on(std::declval<sch>(), std::declval<input>()));
using trip = decltype(ex::on(std::declval<sch>(), std::declval<input>()));
using result = decltype(th::sync_wait(std::declval<trip>()));
static_assert(std::is_same_v<result, std::optional<std::tuple<int>>>);
trip build(sch, int);
result consume(trip&&);

#ifdef PROVIDER
trip build(sch s, int n) { return ex::on(s, ex::just(n) | ex::then(add{2})); }
result consume(trip&& job) { return th::sync_wait(std::move(job)); }
#else
int main() {
  ex::run_loop loop;
  std::thread worker([&] { loop.run(); });
  auto s = loop.get_scheduler();
  auto a = consume(build(s, 40));
  auto b = th::sync_wait(build(s, 41));
  auto c = consume(ex::on(s, ex::just(42) | ex::then(add{2})));
  assert(a && std::get<0>(*a) == 42);
  assert(b && std::get<0>(*b) == 43);
  assert(c && std::get<0>(*c) == 44);

  try {
    consume(build(s, -1));
    assert(false);
  } catch (int error) {
    assert(error == -1);
  }

  auto home = th::get_id();
  auto job = ex::on(s, ex::just() | ex::then([] { return th::get_id(); }))
           | ex::then([&](auto id) { return id == worker.get_id() && th::get_id() == home; });
  auto check = th::sync_wait_with_variant(std::move(job));
  loop.finish();
  worker.join();
  assert(check && std::get<0>(std::get<0>(*check)));

#define SHOW(T) std::printf("%s %zu/%zu\n", #T, sizeof(T), alignof(T))
  SHOW(sch); SHOW(input); SHOW(launch); SHOW(trip); SHOW(result);
  SHOW(th::sync_wait_t); SHOW(th::sync_wait_with_variant_t);
}
#endif
```

```bash
set -eu
flags=(-std=c++26 -D_LIBCPP_ENABLE_EXPERIMENTAL -pthread -nostdinc++
       -isystem "$after/libcxx/test-suite-install/include/c++/v1")
link=(-pthread -nostdlib++ -L"$after/lib" -Wl,-rpath,"$after/lib" -lc++)
for cc in clang++ g++; do
  "$cc" "${flags[@]}" -O2 -DPROVIDER -c probe.cpp -o "provider-$cc.o"
  "$cc" "${flags[@]}" -O2 -c probe.cpp -o "client-$cc.o"
done
nm -C provider-clang++.o client-g++.o | grep -E ' (T|U) (build|consume)\('
bad=0
for p in clang++ g++; do
  for c in clang++ g++; do
    clang++ "provider-$p.o" "client-$c.o" "${link[@]}" -o probe
    ./probe
  done
  for opt in -O0 -O2; do
    so="provider-$p$opt.so"
    "$p" "${flags[@]}" "$opt" -fPIC -DPROVIDER -c probe.cpp -o "$so.o"
    clang++ -shared -Wl,-z,defs "$so.o" "${link[@]}" -o "$so"
    nm -DC --defined-only "$so" > "$so.sym"
    grep ' T build(' "$so.sym"
    grep ' T consume(' "$so.sym"
    if grep -H __sync_wait_state "$so.sym"; then
      bad=1
    fi
    for c in clang++ g++; do
      clang++ "client-$c.o" "./$so" "${link[@]}" -o probe
      ./probe
    done
  done
done
test "$bad" = 0
```
