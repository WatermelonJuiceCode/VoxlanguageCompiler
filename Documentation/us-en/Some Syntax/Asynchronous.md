# Asynchronous Programming (`async & await`)

## What is Asynchrony?

Imagine you are cooking: **boiling water takes 5 minutes**.

- **Synchronous (blocking)**: You stand by the pot for 5 minutes, doing nothing, just waiting for the water to boil.
- **Asynchronous (non-blocking)**: You turn on the heater, then go chop and stir-fry vegetables. When the water boils after 5 minutes, you get a "ding" notification and come back to handle it.

In programs, network requests, file I/O, and heavy computations are all like "boiling water". If you wait passively, **the UI freezes, clicks stop responding, and frame rates drop sharply**.

Vox provides two keywords, `async` and `await`, so you can easily write programs that "work while waiting".

---

## Basic Syntax

### Step 1: Declare an "async function" with `async`

```
using Code;
using Code.asyncio;
using Code.thread;

// Add async before the function; the return type is written as Task<actual return type>
async string loadUserName() {
    thread.sleepMs(1000);  // Simulate a network request that takes 1 second
    return "Alice";
}
```

- `async string` means: "This function takes time to finish and will eventually produce a `string`"
- The underlying return type is `asyncio.Task<string>`, which can be thought of as a **receipt** to claim the result

### Step 2: Start a long-running task with `asyncio.run(...)`

```
asyncio.Task<string> t = asyncio.run(() => {
    thread.sleepMs(1000);
    return "Alice";
});

Debug.log("I am not blocked!");
```

`asyncio.run` dispatches a piece of code to run on a background thread and **immediately returns a receipt**, while the main thread continues execution.

### Step 3: Await the result with `await` (the core)

```
async void start() {
    asyncio.Task<string> t = asyncio.run(() => {
        thread.sleepMs(1000);
        return "Alice";
    });
    
    // ★ Core: await suspends the current coroutine until t completes
    string name = await t;
    Debug.log("Got result: " + name);
}
```

The power of `await`: **it does not idle-wait; it yields the CPU for other work and resumes after the result is ready**. The main thread stays responsive (refreshing UI, handling mouse input, etc.) with no waste of resources.

---

## Three Ways to Retrieve Results

After obtaining a `Task<T>` (receipt), pick one of three approaches to get the result:

### Method 1: `.get()` — Blocking wait

```
asyncio.Task<int> t = asyncio.run(() => 42);
int x = t.get();   // Blocks the current thread until the task completes
```

- Simplest syntax
- **Blocks the thread**, suitable for console programs, not recommended for UI

### Method 2: `.then(...)` — Callback

```
asyncio.Task<int> t = asyncio.run(() => 42);

t.then((val) => {
    Debug.log("Result: " + string(val));   // Invoked automatically once the task finishes
});

Debug.log("Not waiting, keep working");
```

- **Non-blocking**, the main thread proceeds immediately
- Callback triggers automatically when the result arrives
- Good for UI updates: decouple data processing from interface refresh

### Method 3: `await` — Coroutine suspension (Recommended)

```
async void start() {
    asyncio.Task<int> t = asyncio.run(() => 42);
    int x = await t;   // Suspend coroutine, no main thread block
    Debug.log("Result: " + string(x));
}
```

- Syntax looks synchronous while behaving asynchronously
- Valid only inside `async` functions
- Yields CPU to other workloads at the low level

---

## A Complete Example

```
using Code;
using Code.asyncio;
using Code.thread;

async string fetchUser() {
    Debug.log("Start loading user...");
    asyncio.Task<string> t = asyncio.run(() => {
        thread.sleepMs(1000);
        return "Alice";
    });
    
    string name = await t;   // ★ Non-blocking here; main thread refreshes UI
    Debug.log("Load finished: " + name);
    return name;
}

// ---- Main Program ----
asyncio.Task<string> task = fetchUser();

task.then((name) => {
    Debug.log("Callback: Welcome back, " + name);
});

Debug.log("Main thread keeps doing other work...");
thread.sleepMs(2000);
```

Output:

```
Start loading user...
Main thread keeps doing other work...
Load finished: Alice
Callback: Welcome back, Alice
```

Note: The 1-second `sleep` inside `fetchUser()` **does not block the main thread** — the line "Main thread keeps doing other work..." prints right away.

---

## Run Multiple Tasks Concurrently

Since `await` does not block the main thread, you can launch multiple tasks at the same time:

```
async void loadAll() {
    // Two tasks run concurrently in the background
    asyncio.Task<int> t1 = asyncio.run(() => { thread.sleepMs(1000); return 10; });
    asyncio.Task<int> t2 = asyncio.run(() => { thread.sleepMs(1000); return 20; });

    int a = await t1;
    int b = await t2;
    Debug.log("Sum: " + string(a + b));   // Finishes in roughly 1 second, not 2 seconds!
}
```

The two tasks execute in parallel; total elapsed time is only 1 second. This is the biggest advantage of asynchrony.

---

## Common Pitfalls for Beginners

### Pitfall 1: `await` can only be used inside `async` functions

```
async void foo() {
    await something();   // ✓ Valid
}

void bar() {
    await something();   // ❌ Compile error!
}
```

Essentially, `await` means "this function is suspendable". Ordinary functions cannot be suspended, so `await` is forbidden.

### Pitfall 2: Use only `.get()` or `.then()` in ordinary functions

```
asyncio.Task<int> t = asyncio.run(() => 42);

// Inside a normal function:
int x = t.get();       // ✓ Blocking wait
t.then((v) => { ... });// ✓ Callback
// int x = await t;    // ❌ Not allowed
```

### Pitfall 3: Write the payload type as the return type of an `async` function

```
async string foo() { ... }   // ✓ Returns string

// ❌ Wrong:
async Task<string> foo() { ... }    // Double wrapping
```

`async` automatically wraps the return value into `Task<...>`; do not wrap it manually.

### Pitfall 4: `await` is not a faster version of `.get()`

```
// ❌ Wrong! Still blocking
void foo() {
    asyncio.Task<int> t = asyncio.run(() => 42);
    int x = t.get();       // This is blocking
}

// ✓ Correct! Main thread stays free
async void foo() {
    asyncio.Task<int> t = asyncio.run(() => 42);
    int x = await t;       // Suspended, non-blocking
}
```

The difference lies in whether **the thread invoking `foo()` gets stuck**.

### Pitfall 5: Background tasks get killed when the program exits

```
asyncio.Task<int> t = asyncio.run(() => {
    thread.sleepMs(5000);   // 5 seconds
    return 42;
});
// Main program exits here
// The 5-second task may be terminated before completion
```

Workarounds: wait with `.get()`, wait via `thread.sleepMs(...)`, or implement a mechanism to await all tasks before exit.

---

## Underlying Implementation (Only 3 Key Points You Need to Know)

### 1. Vox asynchrony is built on **C++20 native coroutines**

No virtual machine, no garbage collection; it uses the C++ standard library `<coroutine>`. Compiles down to raw CPU instructions for maximum performance.

### 2. The compiler performs implicit code transformation

What you write:

```
async string foo() {
    string x = await bar();
    return x + "!";
}
```

What the compiler generates underneath:

```
vox::Task<vox::String> foo() {
    vox::String x = co_await bar();
    co_return x + "!";
}
```

`return` becomes `co_return`, and `await` becomes `co_await` — standard C++20 coroutine syntax. **You do not need to handle these low-level details**; Vox takes care of it.

### 3. Suspension and resumption are powered by state machines

When `await` encounters an unfinished task:

- Saves all local variables of the function (packed as a checkpoint)
- Releases the CPU for other code
- Restores from the checkpoint and resumes execution once the task completes

This operation costs only nanoseconds, much lighter than thread context switching.

---

## When to Use Asynchrony?

| Scenario | Recommendation |
| --- | --- |
| Network requests (HTTP, Socket) | ⭐⭐⭐ Mandatory async |
| Large file I/O (especially remote files) | ⭐⭐⭐ Mandatory async |
| Loading large images / audio / video | ⭐⭐⭐ Recommended async |
| Heavy mathematical computation (> 100ms) | ⭐⭐ Async acceptable |
| Per-frame lightweight logic | ❌ Do not use; run synchronously |
| Simple arithmetic | ❌ Run synchronously; async adds overhead |

**One guiding rule**: **"Will this block the main thread?"** Use async if yes; use sync if no.

---

## Summary

Three core keywords for async in Vox:

- **`async`**: Marks a function that takes time to complete
- **`await`**: Waits for completion without blocking the main thread
- **`asyncio.run(...)`**: Dispatches long-running work to the background

Three result-retrieval options:

- **`.get()`**: Simple but thread-blocking
- **`.then(...)`**: Callback-based, non-blocking
- **`await`**: Coroutine suspension, clean and idiomatic

One-sentence takeaway: **Let long-running tasks and UI refresh run concurrently without blocking each other. That is the purpose of asynchrony.**

You are now ready to write smooth, non-blocking Vox async code. Try implementing a UI that loads data while showing a progress bar!