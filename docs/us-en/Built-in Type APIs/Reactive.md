# Reactive<T>

Reactive value wrapper with change notifications. Declared with the `@reactive` syntax; reads behave as T, writes update the value and notify listeners.

## API
- `r = value`: write; if changed (when T supports `==`), invoke listeners in registration order using a snapshot of the listener list; returns the Reactive itself.
- Reading `r` converts implicitly to T.
- `r.onChange(callback)`: register callback receiving the new value (typed T or `any` depending on signature); returns an `int` listener id.
- `r.removeChange(id)` removes by id (missing id is ignored); `r.offChange(id)` is an alias.
- `r.clearChange()` removes all listeners.
- Common arithmetic/comparison operators with T are available through runtime overloads.

## Cautions
Use for UI/configuration progress where value changes drive updates. Writing the same value does not notify (when equality is available). Save the id if you need to unsubscribe. Snapshot semantics mean listeners added during callbacks are not called in the current notification. Updating the same Reactive inside a callback may re-enter; guard against loops. See the Reactive documentation.
