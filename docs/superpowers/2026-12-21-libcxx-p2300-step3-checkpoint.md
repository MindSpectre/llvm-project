# libc++ P2300 step 3 review

From `582c7b1c55d0` to `b3317db09f23`, experimental C++26 `<execution>` and
`std` gain sender adaptor closures, scope concepts, coroutine utilities and,
with threads, `run_loop`. The shared sender implementation is private.
Stop tokens, PSTL, feature-test claims and stable ABI lists are unchanged.

## Implementation and wording choices

- `sender_adaptor_closure` supports both pipe forms. Composition forwards
  the argument and both closures with their cvref categories, including
  move-only rvalues.
- `scope_token` checks that `try_associate()` returns a `scope_association`
  and that wrapping a test sender yields a `sender_in` for `env<>`.
- The [basic sender](../../libcxx/include/__execution/basic_sender.h)
  follows [P4354R0](https://wg21.link/P4354R0) in letting each tag select
  its operation at connection. By default, child receivers point to a
  stable base and ordinary product members hold immovable child operations
  constructed in place. Forwarded environments borrow both reference
  categories and own prvalues.
- Two details differ from `[exec.snd.expos]`. Moving the product uses each
  element's declared category to keep `T&` aliases and restore `T&&` elements
  as rvalues. The state hook is conditionally `noexcept` so allocator-aware
  construction failures propagate from `connect`.
- The default child signature check uses `env<>` for an omitted environment.
  Each tag's `__get_completion_signatures` hook receives the original optional
  environment pack, preserving the distinction from an explicit `env<>`.
- [`run_loop`](../../libcxx/include/__execution/run_loop.h) links operations
  into a FIFO without allocating queue nodes. It unlinks each operation and
  releases the mutex before dispatch, so completion can destroy the operation.
  `finish()` lets the queue drain. The scheduler and sender each borrow the
  loop through a pointer. The sender returns the scheduler by value as its
  attributes. Progress is `weakly_parallel` because it depends on the runner.
- The [pinned wording](https://github.com/cplusplus/draft/blob/ab4b978e6fe44d3591758db789de9f3c59770f26/source/exec.tex)
  in `[exec.run.loop.types]` queries the receiver directly. Dispatch uses
  `std::get_stop_token(execution::get_env(receiver))` to agree with the
  environment used for completion signatures. An unstoppable token removes
  the need for `set_stopped`.
- `as_awaitable` checks a direct customization with the promise's transformation.
  `with_awaitable_senders` deduces that member's result separately to avoid
  recursive checks. The sender awaiter owns the operation, stores a value or
  exception before resuming, and routes stopped completion through
  `unhandled_stopped()`. Resumption can destroy the awaiter immediately.
  The receiver environment borrows references returned by the promise's
  `get_env()` and owns prvalues, including immovable ones. A forwarding query
  can therefore return a reference into an owned environment for as long as
  the receiver environment lives.

## Verification

Linux x86-64, Release, ABI v1, pthreads, hardening off. Clang 22.1.8 and
GCC 16.2.1 used the same installed libc++ headers.

| Check | Result |
| --- | --- |
| Clang C++26, both thread and execution suites, version tests, `std` and module map | 428 passed, 13 unsupported, 0 failed |
| Execution suites and standard stop-token tests | 80 passed with Clang modules and 80 passed with exceptions disabled |
| Same selection in experimental C++23 and ordinary C++26 | 32 passed, 48 unsupported in each mode. Both compilers confirmed selected new names were absent |
| Header and module integration | 9 selected header checks passed. Clang accepted three `import std` clients in syntax checks |
| Both compilers, syntax only | 33 positive execution tests, individual installed `__execution` headers with exceptions disabled, and a scheduler client with threads disabled via a configuration overlay |

The four supplemental sanitizer clients were local probes. Both compilers
ran the first three with exceptions on and off.
They exercised 100 cross-thread pipelines with 50 stop requests, 60 receivers
that destroyed the enclosing operation through two basic senders, and 100
coroutines that resumed on the loop thread and then awaited a sender
that immediately delivered 42. All three passed Clang ASan+UBSan and
separate TSan runs. A fourth client verified per-producer order under TSan
across 6,144 submissions from four producers.

## ABI observations

All 1,976 defined dynamic symbol name/type pairs in `libc++.so.1` matched
step 2. `run_loop` remains header-defined. Its client still refers to existing
mutex, condition variable, `__throw_system_error` and `terminate` symbols.
Both compilers measured these layouts in bytes.

| Type | Size | Alignment |
| --- | ---: | ---: |
| `run_loop` | 112 | 8 |
| Scheduler or schedule sender | 8 | 8 |
| Two-pointer receiver | 16 | 8 |
| Connected operation for that receiver | 40 | 8 |
| Empty pass-through closure | 1 | 1 |
| Composition of two such closures | 2 | 1 |

All four Clang/GCC provider and client pairings completed exactly once,
after `run()` began. `nm -C` shows that `prepare` exposes the private scheduler
and composed closure types and `submit` exposes the operation type. Client
interfaces using these types depend on the headers and configuration even
when shared library exports match.

## Reproducing the checks

From the source root, set `after` to a Clang runtimes build with libc++,
libc++abi and libunwind and `before` to a matching step 2 build.

```bash
cmake --build "$after" --target cxx-test-depends
"$after/bin/llvm-lit" -sv --param std=c++26 \
  libcxx/test/{std,libcxx}/{thread,exec} \
  libcxx/test/std/language.support/support.limits/support.limits.general/{execution,stop_token}.version.compile.pass.cpp \
  libcxx/test/std/modules/std.pass.cpp libcxx/test/libcxx/headers_in_modulemap.sh.py
for b in "$before" "$after"; do
  nm -D --defined-only --format=posix "$b/lib/libc++.so.1" |
    cut -d' ' -f1-2 | sort > "$b/exports"
done
diff -u "$before/exports" "$after/exports"
```

Save the following as `probe.cpp` and compile it twice for a mixed client.

```cpp
#include <cstdio>
#include <execution>
#include <utility>
namespace ex = std::execution;
struct receiver {
  using receiver_concept = ex::receiver_tag;
  ex::run_loop* loop;
  int* count;
  void set_value() && noexcept {
    ++*count;
    loop->finish();
  }
};
struct pass : ex::sender_adaptor_closure<pass> {
  template<ex::sender S> S operator()(S s) const noexcept { return s; }
};
using scheduler = decltype(std::declval<ex::run_loop&>().get_scheduler());
using send = ex::schedule_result_t<scheduler>;
using op = ex::connect_result_t<send, receiver>;
using closure = decltype(pass{} | pass{});
op prepare(scheduler, receiver, closure);
void submit(op&);

#ifdef PROVIDER
op prepare(scheduler s, receiver r, closure c) {
  return ex::connect(ex::schedule(s) | std::move(c), std::move(r));
}
void submit(op& state) { ex::start(state); }
#else
int main() {
  ex::run_loop loop;
  int calls = 0;
  auto state = prepare(loop.get_scheduler(), {&loop, &calls}, pass{} | pass{});
  submit(state);
  if (calls != 0) return 1;
  loop.run();
#define REPORT(T) std::printf("%s %zu/%zu\n", #T, sizeof(T), alignof(T))
  REPORT(ex::run_loop);
  REPORT(scheduler);
  REPORT(send);
  REPORT(receiver);
  REPORT(op);
  REPORT(pass);
  REPORT(closure);
  return calls != 1;
}
#endif
```

```bash
flags=(-std=c++26 -D_LIBCPP_ENABLE_EXPERIMENTAL -O2 -pthread -nostdinc++
       -isystem "$after/libcxx/test-suite-install/include/c++/v1")
clang++ "${flags[@]}" -DPROVIDER -c probe.cpp -o provider.o
g++ "${flags[@]}" -c probe.cpp -o client.o
nm -C provider.o client.o
clang++ -pthread -nostdlib++ provider.o client.o -L"$after/lib" \
  -Wl,-rpath,"$after/lib" -lc++ -o probe
./probe
```

## Remaining gaps

The [step 2 limitations](2026-12-21-libcxx-p2300-step2-checkpoint.md#open-review-points)
still apply, including awaiter lookup and late diagnosis of malformed
environment-free signatures without constexpr exception support. Only the
C++26 include trace was compared with both the C++26 and C++29 snapshots.
Standard sender algorithms, synchronous waits, async scope classes, tasks
and the parallel scheduler backend remain outside this checkpoint.
