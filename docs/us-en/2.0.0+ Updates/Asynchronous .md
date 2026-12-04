This is **the most hardcore and exciting** low-level upgrade to the Vox language to date. From this moment on, Vox officially joins the ranks of modern languages!

---

# Asynchronous Programming and Coroutines (`async / await`)

## I. Why Do We Need Asynchrony?

Before asynchrony, your code had only two states: **frozen**, or **callback hell**.
If you execute a 3-second network request or file decompression on the UI thread, the entire interface will completely freeze, and the user can't even click the mouse.

To solve this problem, Vox early on introduced `thread` and an async library based on `std::async`. But underneath, it was still a **blocking** model — when the main thread calls `.get()`, it still gets stuck dead.

**True modern asynchrony (non-blocking)** should work like this:
You let the background compute something; before it's done, the main thread can keep drawing the UI. Once it's done, the main thread comes back and continues. In C++, this is called **Coroutines**.

---

## II. How to Use Coroutines?

Vox fully opens up C++20's native coroutines, letting you write perfectly "asynchronous" code using an almost "synchronous" mindset:

```vox
using Code;
using Code.asyncio;
using Code.thread;

// 1. Use the async keyword to declare a coroutine function that returns Task<T>
asyncio.Task<string> loadUserData() {
    Debug.log("Starting data request...");
    
    // 2. Launch a background time-consuming task
    asyncio.Task<string> t = asyncio.run(() => {
        thread.sleepMs(1000); 
        return "User: Alice";
    });

    // 3. Core magic: wait for it to complete, and the main thread doesn't freeze at all!
    string result = await t; 
    
    Debug.log("Got the data: ", result);
    return "Loading complete: " + result; // Automatically converted to co_return
}


// Start the coroutine (non-blocking)
asyncio.Task<string> task = loadUserData();

// You can register a callback that executes automatically when it's done
task.then((val) => {
    Debug.log("Callback triggered: ", val);
});

// The main thread continues doing other things
Debug.log("I'm refreshing the UI, completely not frozen!");
thread.sleepMs(2000);
```

### Why Can It Participate in Arithmetic Like a Normal Variable?
You might wonder: `progress` is now a `Reactive<int>` object — can I still do `progress = progress + 10;` or `if (progress > 50)`?
**Absolutely!**
Vox and the underlying C++ perfectly smooth over the differences, letting you use it just like a normal `int`:
```vox
int nextStep = progress + 10; // Automatically implicitly converted to a plain int for arithmetic
```

---

## III. A Major Overhaul Under the Hood: From C++17 to C++20

You might ask, why go to all the trouble of switching the compiler backend from C++17 to C++20?
Because **C++17 has no coroutines at all!**

In C++17, to achieve non-blocking behavior, you could only use extremely grueling callback nesting, or extremely complex assembly-level "stackful coroutines." But **C++20 officially introduced the `<coroutine>` library**. After upgrading the backend to C++20, we directly got to freeload off the top-tier infrastructure refined by the C++ standards committee over many years: **Stackless Coroutines**.

---

## IV. Extremely Hardcore Low-Level Magic

The few lines of `async/await` you type in Vox trigger a "plastic surgery" of code generation at the bottom level.

### 1. Quietly Changing the Function Body: `co_return` Injection
When the Vox compiler discovers that a function's return type is `Task<T>` and its body contains the `await` keyword, it immediately marks the function as a "coroutine."
When it parses `return "Loading complete";` inside the function body, it automatically rewrites it into C++'s **`co_return "Loading complete";`**.

### 2. The Heart of C++ Coroutines: `promise_type`
After generating functions with `co_await` and `co_return`, the C++ compiler needs to know how to manage their lifecycle. So, we implemented an extremely lean `Task<T>` class in `vox_runtime.h`:

```cpp
template <typename T>
struct Task {
    // This nested class tells the C++ compiler: I am a coroutine!
    struct promise_type {
        std::shared_ptr<T> value = std::make_shared<T>();
        
        // Suspend immediately on start, handing control back to the main thread
        std::suspend_always initial_suspend() { return {}; }
        // Also suspend at the end to prevent the coroutine frame from being destroyed immediately
        std::suspend_always final_suspend() noexcept { return {}; }
        
        // Get the coroutine handle
        Task get_return_object() { 
            return Task{ std::coroutine_handle<promise_type>::from_promise(*this) }; 
        }
        
        // Intercept the value of co_return
        void return_value(T v) { *value = v; }
        void unhandled_exception() { std::terminate(); }
    };
    // ...
};
```

### 3. `await` Suspension and Resumption: The Mastermind
When the main thread reaches `await t`, Vox generates C++'s `co_await t`.
At this point, the underlying `Awaiter` is triggered:
1. **Suspend the main thread**: If the task isn't complete, the main thread is suspended, and the CPU goes off to run other logic (like drawing the UI).
2. **Background monitoring**: `await_suspend` secretly spins up a background thread to wait for `t` to finish.
3. **Precise wake-up**: When `t` finishes, the background thread immediately calls `caller.resume()`, waking the main thread to continue running.

### 4. Why Use `shared_ptr` to Store the Return Value?
In native C++ coroutines, if the main thread ends and the coroutine object is destructed, the return value inside it vanishes into thin air. If the `.then()` callback thread is reading this value at that moment, a segfault occurs.
Therefore, in the underlying `promise_type`, we use **`std::shared_ptr<T> value`** to store the return value. No matter how the coroutine frame is destroyed, as long as the `.then()` callback exists, the `shared_ptr` reference count won't be zero, and the data will always be safe.

---

## V. The Development Experience of Modern Asynchrony

After switching the backend to C++20, Vox's async performance is completely maxed out:
- **Zero GC overhead**: No virtual machine garbage collection at all — pure C++ stack frames and `shared_ptr` management.
- **Synchronous syntax, asynchronous performance**: Suspends automatically on `await`, wakes automatically when done — code logic flows in order, and your brain doesn't have to split itself to piece together callbacks.
- **Perfect concurrency**: You can launch dozens of `asyncio.run` simultaneously, and they'll run concurrently in the background happily; the main thread just sits back and enjoys the results with `await`.

```vox
async void runConcurrently() {
    // Two tasks start running simultaneously (each takes 1 second)
    asyncio.Task<int> t1 = asyncio.run(() => { thread.sleepMs(1000); return 10; });
    asyncio.Task<int> t2 = asyncio.run(() => { thread.sleepMs(1000); return 20; });

    // This only waits about 1 second, not 2!
    int r1 = await t1;
    int r2 = await t2;
    Debug.log("Sum: ", r1 + r2); // Outputs 30
}
```

**From C++17 to C++20, Vox has completed a magnificent transformation.** What you now have is not just a language with smart pointers and type erasure, but a supercharged programming language with a **modern coroutine engine, extreme non-blocking behavior, and zero extra runtime overhead**!