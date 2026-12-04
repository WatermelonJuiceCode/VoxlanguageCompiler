# Asynchronous Tasks (asyncio.v)

`Code.asyncio` provides the basic "run something in the background and collect the result later" primitive. Hand a function or lambda to `run()` and it immediately returns a `Task<T>` handle while the work happens on a background thread. You can then block on `.get()`, register a callback with `.then(...)`, or `await` it inside an `async` function.

```vox
using Code;
using Code.asyncio;
```

> Call through the `asyncio.` prefix, e.g. `asyncio.run(...)` or `asyncio.Task<int>`.

---

## 1. Minimal Example

```vox
using Code;
using Code.asyncio;
using Code.thread;

asyncio.Task<int> t = asyncio.run(() => {
    thread.sleepMs(200);
    return 21 * 2;
});

Debug.log("main keeps working");
Debug.log("result = ", t.get());   // 42
```

The task starts as soon as `run()` returns; `get()` only waits for it.

---

## 2. `asyncio.run`

```vox
asyncio.Task<T> run(any fn)
```

| Parameter | Type | Description |
|---|---|---|
| `fn` | `any` | Function or lambda to run in the background |

- Returns `Task<T>`, where `T` is inferred from the lambda's return value.
- The task starts inside `run()`; it does not wait for the first `get()`.
- A lambda with no return value produces `Task<void>`:

```vox
asyncio.Task<void> t = asyncio.run(() => {
    Debug.log("background work done");
});

t.get();   // wait for completion; no value
```

---

## 3. `asyncio.Task<T>`

`Task<T>` is a receipt for a future value. It holds task state and the result, not your business data.

| Method / form | Returns | Description |
|---|---|---|
| `get()` | `T` | Block the current thread until the task finishes and return its value |
| `then(callback)` | — | Run a callback on the worker thread when the task finishes; non-blocking |
| `await task` | `T` | Suspend the current `async` function without blocking the thread |

### 3.1 `.get()`: Blocking Wait

```vox
asyncio.Task<string> t = asyncio.run(() => {
    thread.sleepMs(100);
    return "Alice";
});

string name = t.get();
Debug.log(name);   // Alice
```

- Simplest option, but it blocks the calling thread. Avoid it in a UI loop or anywhere responsiveness matters.
- If the task threw, `get()` rethrows that exception.
- Calling `get()` again on the same task is fine; a finished task returns immediately.

### 3.2 `.then(...)`: Callback

```vox
asyncio.Task<int> t = asyncio.run(() => {
    thread.sleepMs(100);
    return 42;
});

t.then((value) => {
    Debug.log("background result: ", value);
});

Debug.log("not waiting, moving on");
```

- Non-blocking: the main thread continues immediately.
- The callback runs on the worker thread that completed the task, **not on the main thread**. Switch back to the main thread before touching UI.
- If the task fails, the callback is not invoked and receives no error. Use `get()` or `await` when errors matter.
- Exceptions thrown inside the callback are swallowed; they do not reach the caller.

### 3.3 `await`: Coroutine Suspension

```vox
using Code;
using Code.asyncio;
using Code.thread;

async string loadName() {
    asyncio.Task<string> t = asyncio.run(() => {
        thread.sleepMs(100);
        return "Alice";
    });

    string name = await t;   // suspends this coroutine, not the thread
    return name;
}

asyncio.Task<string> task = loadName();
Debug.log(task.get());       // Alice
```

- `await` is only legal inside an `async` function. Ordinary functions must use `get()` or `then()`.
- `async` wraps the return type in `Task<...>` automatically. Write `async string foo()`, not `async Task<string> foo()`.
- Start several tasks first, then await them: total time is the slowest task, not the sum.

```vox
async void loadAll() {
    asyncio.Task<int> t1 = asyncio.run(() => { thread.sleepMs(1000); return 10; });
    asyncio.Task<int> t2 = asyncio.run(() => { thread.sleepMs(1000); return 20; });

    int a = await t1;
    int b = await t2;
    Debug.log("sum = ", a + b);   // 30 after about one second, not two
}
```

---

## 4. Choosing How to Collect

| Approach | Blocks caller? | Usable in | Good for |
|---|---|---|---|
| `.get()` | Yes | Any function | Console apps, one-time waits during startup |
| `.then(...)` | No | Any function | Callback-style or event-driven handling |
| `await` | No | Only `async` functions | Synchronous-looking code that must not block |

---

## 5. Notes & Limitations

- **Worker threads are detached**: the runtime detaches the thread, so program exit does not wait for unfinished tasks. If you need the result, call `get()` / `await`, or give the task time with `thread.sleepMs(...)`.
- **Handle errors explicitly**: `get()` and `await` rethrow task exceptions, but `.then()` neither fires nor reports on failure, which makes failures easy to miss.
- **Callbacks are off the main thread**: `.then()` callbacks run on the worker thread. Touching UI from there can break, so marshal back to the main thread.
- **Do not block the UI with `get()`**: it freezes the window loop. Use `then` or `await` instead.
- **One result per task**: there is no cancellation, timeout, progress reporting or task groups. Build those in your own layer.
- **Shared data needs synchronization**: multiple tasks writing the same mutable object get no locking; synchronize yourself.
- **Do not construct `Task` manually**: the type is meant to be returned by `run()`. A hand-made empty task does no work.
