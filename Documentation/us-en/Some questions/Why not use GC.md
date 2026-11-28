### Why Does Vox Firmly Refuse to Use GC (Garbage Collection)?

Because Vox's design philosophy is **"native, blazing fast, zero compromise."** The backend has already switched to C++20, and there's absolutely no need — nor should we — carry the huge historical baggage of GC.

There are four specific reasons:

#### 1. Absolutely No "Global Pause" (Stop-The-World)
Modern GC (like Java, Go, C#'s GC) almost inevitably comes with "global pauses" when cleaning up memory. If Vox is used for games or UIs, a background memory scan would cause frame drops and mouse stutters. **Vox's code must run smoothly at high frequencies of 60 or 120 FPS — it must never hiccup because of memory reclamation.**

#### 2. Don't Want a "Virtual Machine" Drag
If GC existed, Vox would have to carry an enormous Runtime or even a virtual machine (VM). That would make compiled programs extremely bloated. But Vox today compiles into a clean, dependency-free C++ native executable — double-click to launch instantly, with performance reaching the CPU's limits.

#### 3. The C++ Foundation Already Has a Better "Invisible Cleanup" Mechanism
Vox doesn't require you to manually write `delete`. Because at the backend, we use C++'s extremely mature **"RAII"** and **"reference counting (`std::shared_ptr`)"** mechanisms (the same concept as Apple's Swift ARC):
- **Stack memory**: Local variables are automatically destroyed the moment they leave scope, with zero overhead.
- **Heap memory**: Who's still using this memory block? There's a counter underneath. Once nobody references it (reference count hits zero), it is **immediately, instantly** released — no delay, no stutter.

#### 4. Return Memory Control to the Developer
The biggest problem with GC is that it's a "black box" — you don't know when it runs or how. In Vox, objects created via `any`, `Reactive`, or various containers have absolutely transparent lifetimes. Even in the rare case of "mutual references" (e.g., A points to B, B points to A) causing a memory leak, simply adding a `weak ref` at the language level or manually breaking the cycle resolves it cleanly.

---
**Summary:**
**Let C++'s low level do the work, let Vox's syntax be lazy.** Between performance and development experience, Vox chose "both" — abandoning heavy GC and using C++20's极致 stack frames and smart pointers to give you a modern programming experience that's both safe and blazing fast!