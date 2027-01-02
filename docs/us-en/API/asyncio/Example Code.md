# asyncio Example Code

This page is a companion to the [asyncio API reference](asyncio.md). It covers `Code.asyncio`'s `run()`, `Task<T>.get()`, `Task<T>.then(...)`, and `await`. Background work comes from `Code.asyncio`; the examples use `thread.sleepMs(...)` to simulate slow work, so they also import `Code.thread`:

```vox
using Code;
using Code.asyncio;
```

> `run()` returns `Task<T>` and starts the work immediately on a background thread. `T` is inferred from the lambda's return type; a lambda without a value yields `Task<void>`.

## 1. Minimal Runnable Example

```vox
using Code;
using Code.asyncio;
using Code.thread;

asyncio.Task<int> t = asyncio.run(() => {
    thread.sleepMs(100);   // simulate background work
    return 21 * 2;
});

Debug.log("main keeps working");     // print order depends on thread scheduling
Debug.log("result = ", t.get());     // block until the work finishes; prints 42
```

The task has already started when `run()` returns; `get()` only waits for it. The main thread can do its own work before waiting.

## 2. `asyncio.run`

```vox
using Code;
using Code.asyncio;

// With a value: T is inferred from the lambda as string
asyncio.Task<string> name = asyncio.run(() => "Vox");
Debug.log(name.get());   // Vox

// Without a value: Task<void>; get() only waits for completion
asyncio.Task<void> job = asyncio.run(() => {
    Debug.log("background side effect finished");
});
job.get();
```

`run(any fn)` accepts a function or lambda. It starts the task immediately and returns the handle; the task does not wait for the first `get()` to begin. Use `Task<void>` for side-effect-only work.

## 3. `Task<T>.get()`: Blocking Wait

```vox
using Code;
using Code.asyncio;
using Code.thread;

asyncio.Task<int> t = asyncio.run(() => {
    thread.sleepMs(50);
    return 42;
});
Debug.log(string(t.get()));   // 42: blocks until the task completes
Debug.log(string(t.get()));   // a finished task returns the same result immediately

// If the task throws, get() rethrows in the calling thread
asyncio.Task<int> bad = asyncio.run(() => {
    thread.sleepMs(10);
    raise Exception("worker failed");
    return 1;
});
try {
    int value = bad.get();
    Debug.log(string(value));
} catch (Exception e) {
    Debug.log("caught the background task exception");
}
```

`get()` is the simplest option but blocks the calling thread. Do not use it in a UI loop or anywhere responsiveness matters. Calling `get()` again on the same finished `Task` is safe.

## 4. `Task<T>.then(...)`: Callbacks

```vox
using Code;
using Code.asyncio;
using Code.thread;

asyncio.Task<int> t = asyncio.run(() => {
    thread.sleepMs(100);
    return 42;
});

t.then((value) => {
    Debug.log("background result: ", value);
});
Debug.log("not waiting, moving on");

// Only lets this example observe the callback before process exit;
// real programs should synchronize with their own primitive
thread.sleepMs(250);
```

`Task<void>` can also register a zero-argument callback:

```vox
using Code;
using Code.asyncio;
using Code.thread;

asyncio.Task<void> job = asyncio.run(() => {
    thread.sleepMs(50);
});
job.then(() => {
    Debug.log("background job finished");
});
thread.sleepMs(150);   // demo only; real programs must wait themselves
```

`then(callback)` does not block. The callback runs on the background thread that completed the task, **not on the main thread**. If the task fails, the callback is not invoked and receives no error; exceptions thrown by the callback are swallowed. Use `get()` or `await` when errors matter, and marshal back to the main thread before touching UI.

## 5. `await`: Suspending a Coroutine

`await` is legal only inside `async` functions. `async` automatically wraps the declared return type in `Task<...>`, so write `async string foo()`, not `async Task<string> foo()`.

```vox
using Code;
using Code.asyncio;
using Code.thread;

async string loadName() {
    asyncio.Task<string> inner = asyncio.run(() => {
        thread.sleepMs(100);
        return "Alice";
    });

    string name = await inner;   // suspend this coroutine without blocking the thread
    return name;
}

asyncio.Task<string> task = loadName();
Debug.log(task.get());           // Alice
```

Start several tasks first, then await them one by one; total time is the slowest task, not the sum:

```vox
using Code;
using Code.asyncio;
using Code.thread;

async void loadAll() {
    asyncio.Task<int> t1 = asyncio.run(() => { thread.sleepMs(200); return 10; });
    asyncio.Task<int> t2 = asyncio.run(() => { thread.sleepMs(200); return 20; });

    int a = await t1;
    int b = await t2;
    Debug.log("sum = ", a + b);   // both run concurrently: 30 after about 200 ms
}

asyncio.Task<void> all = loadAll();
all.get();                          // wait for the whole coroutine
```

Ordinary functions cannot use `await`; they must use `get()` or `then()`. An `async` function declared `async void` returns `Task<void>`.

## 6. Choosing How to Collect the Result

| Approach | Blocks the caller? | Usable in | Good for |
|---|---|---|---|
| `.get()` | Yes | Any function | Console apps, one-time waits during startup |
| `.then(...)` | No | Any function | Callback-style or event-driven handling |
| `await` | No | Only `async` functions | Synchronous-looking code that must not block |

## 7. Notes

- **Worker threads are detached**: they are detached after starting, and process exit does not wait for unfinished tasks. If you need the result, call `get()` / `await`; otherwise synchronize and wait yourself.
- **Handle errors explicitly**: `get()` and `await` rethrow task exceptions, while `then()` neither fires nor reports when the task fails.
- **Callbacks are off the main thread**: `then()` callbacks run on a worker thread; do not touch UI directly from them.
- **Do not call `get()` in a UI event loop**: it freezes the interface. Use `then` or `await` instead.
- **`Task` has no cancellation, timeout, progress, or task groups**: build those in your own layer.
- **Shared data is not synchronized**: multiple tasks writing the same mutable object need your own locking, or give each task its own data and merge afterward.
- **Do not construct `Task` manually**: the type is meant to be returned by `run()` or an `async` function.

## 8. Coverage Check

`Code.asyncio` exposes no public constants; the public surface is top-level `run`, `Task<T>`'s `get` / `then`, and the `await` syntax. All appear in `vox` code blocks above:

| Public API | Example sections |
|---|---|
| `asyncio.run(any fn)` | 1, 2 |
| `asyncio.Task<T>.get()` | 1, 2, 3, 5 |
| `asyncio.Task<T>.then(callback)` (including the zero-argument `Task<void>` callback) | 4 |
| `await task` | 5 |
| `async` functions returning `Task<T>` / `Task<void>` | 5 |

Coverage notes: `get()` and `then()` appear with `Task<int>`, `Task<string>`, and `Task<void>` receivers. `await` covers both value-returning and `async void` forms. In normal usage `Task<T>` comes from `run()` or an `async` function; the examples do not construct it by hand.

## Summary

Typical workflow:

1. Hand work to `asyncio.run(() => { ... return value; })` and immediately receive a `Task<T>`.
2. Let the main thread continue with other work.
3. In ordinary functions, wait with `t.get()` (startup or console apps) or register `t.then((value) => { ... })` (event code that must not yield control).
4. In `async` functions, `await t` suspends the coroutine without blocking the thread while keeping a synchronous-looking style. Start several tasks first and await them in sequence to wait concurrently.

Choosing methods: use `Task<void>`'s `get()` / `await` when there is no value; use `Task<T>`'s `get()` / `await` when there is one; use `then()` for non-blocking callbacks. `then()` does not report task failure, so prefer `get()` or `await` with `try` / `catch` when errors matter.

Notes: worker threads are detached, so wait for results you need before the process exits. `then()` callbacks run off the main thread, and neither callback exceptions nor task exceptions are reported automatically. Do not block the UI thread with `get()`. `Task` has no cancellation, timeout, progress, or task-group API. Synchronize shared mutable data yourself, and do not construct `Task` by hand.
