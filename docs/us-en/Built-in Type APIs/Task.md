# Task

Asynchronous task handle. `Task<T>` represents work eventually producing T (or an exception); `Task<void>` has no result.

## API
- `task.get()`: wait for completion and return T; rethrows a task exception; starts the task if not started.
- `task.then(callback)`: register a completion callback (accepts T or `any` depending on its signature); if already complete it is called immediately; returns the Task for chaining/additional registrations.
- `await task`: inside async/coroutine functions wait and obtain T.
- `task.ready()` is recognized by the parser as a readiness query (its availability depends on the built Task runtime); prefer `get()` / `await` / `then()`.

## Cautions
Use Task for async/IO/parallel work, not ordinary synchronous logic. Callbacks may run immediately if the task is already done, or on another thread; protect shared state. `get()` blocks and propagates exceptions; do not block a GUI event loop indefinitely. Keep the program alive until needed results complete; see the Asynchronous documentation and asyncio API.
