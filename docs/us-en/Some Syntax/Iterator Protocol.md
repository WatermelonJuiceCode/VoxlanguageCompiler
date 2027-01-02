# Iterator Protocol: Pull-Based (Lazy) Iteration

Vox's `foreach` and list comprehensions pull elements one at a time through the iterator protocol; they never build a full result list of the input first. A custom iterable class only implements four magic methods, whose signatures the compiler validates (see [Magic Methods](<Magic Methods.md>)).

## 1. The Protocol

An iterable (collection) provides:

```vox
IteratorType _begin_();
```

`_begin_()` is called once per loop and returns a fresh iterator state. The iterator object provides:

| Method | Signature | When called |
|---|---|---|
| `_begin_` | no parameters; returns a non-`void` iterator | once before entering the loop |
| `_done_` | no parameters; returns `bool` | before every iteration; stops when `true` |
| `_current_` | no parameters; returns a non-`void` current element | once at the start of each active iteration |
| `_next_` | no parameters; returns `void` | after the loop body advances the iterator; `continue` also runs it, while `break` / `return` / exceptions do not |

So it is lazy:

- Entering the loop only calls `_begin_()` to create iterator state; it does not generate all elements up front.
- Each iteration reads `_current_()` only once; elements can be computed on demand and do not need to live in a `List` or array.
- `_next_()` runs after the loop body, so the body always observes the current element, not the next state.
- `break` stops immediately and does not call `_next_()` just to advance; `continue` advances normally because `_next_()` is the `for` increment expression.
- Infinite iterators (`_done_()` always `false`) are possible; stop them with `break` or `return` in the body.

## 2. Example: a Natural-Number Stream

```vox
using Code;

class Naturals {
    public int n = 1;

    public Naturals _begin_() {
        return new Naturals();
    }
    public bool _done_() {
        return false;             // infinite sequence
    }
    public int _current_() {
        return self.n;
    }
    public void _next_() {
        self.n += 1;
    }
}

int sum = 0;
foreach (int x; x in new Naturals()) {
    if (x > 5) { break; }
    sum += x;
}
// sum == 15; only 1..6 were visited, not infinitely many precomputed elements
```

The iterator returned by `_begin_()` must have independent position state. Nested loops each call `_begin_()`, so they do not share iteration positions.

## 3. Generated C++

`foreach` expands into an ordinary C++ `for` loop. The code below is based on the actual output of `vox run file.v -v c`, with diagnostic `FrameGuard`s, indentation and namespace wrappers omitted:

```cpp
// foreach (int v; v in s) { use(v); }
{
    auto&& __vox_coll_0 = s;
    auto __vox_it_storage_0 = vox::vox_with_object(__vox_coll_0)._begin_();
    auto&& __vox_it_0 = vox::vox_with_object(__vox_it_storage_0);
    for (; !__vox_it_0._done_(); __vox_it_0._next_()) {
        int v = (int)vox::vox_cast_int(__vox_it_0._current_());
        use(v);
    }
}
```

Key points:

- For a named object `__vox_coll_0` is a reference (`auto&&`); for a temporary such as `new Seq()` the compiler actually emits `auto&& __vox_coll_0 = Seq();`, keeping the temporary alive for the loop scope.
- `__vox_it_storage_0` stores the `_begin_()` result and `__vox_it_0` refers to it. `auto&&` lets both value-class iterators and `_del_` classes' `std::shared_ptr` iterators call protocol methods; `vox::vox_with_object` dereferences shared_ptr.
- `_done_()` is the `for` condition; `_current_()` is at the top of the body; `_next_()` is the third `for` clause. The order is strictly **begin → done → current → body → next → done → …**.
- `continue` jumps to the third clause and runs `_next_()`; `break` exits without running it.
- Basic-type loop variables generate casts such as `vox::vox_cast_int`; user-class element variables use `auto&& name = __vox_it_0._current_();`.

A multi-variable `foreach` creates one iterator per iterable and uses an immediately invoked lambda as the increment expression to advance only iterators that are not done:

```cpp
for (; !__vox_it_0._done_() || !__vox_it_1._done_();
     ([&]() {
         if (!__vox_it_0._done_()) { __vox_it_0._next_(); }
         if (!__vox_it_1._done_()) { __vox_it_1._next_(); }
     }())) {
    // _current_() is read only for iterators that are not done
}
```

A shorter iterator therefore stays exhausted instead of being advanced repeatedly; the loop runs until all iterators are done.

When the loop variable is a user-class type (for example `foreach (Pipe p; p in pipes)`), the compiler saves the iterable once in a snapshot (`auto __vox_coll_0 = ...`) before entering the loop. This protects against the body deleting the current element from the container and invalidating its iterator. It is a safety snapshot of the container itself, **not** eager generation of all yielded elements; ordinary value-element custom iterators take the reference path and do not copy the whole container.

## 4. List Comprehensions

List comprehensions use the same protocol and `add` each result to an output list. For example:

```vox
List<int> doubled = [v * 2; int v in new Seq()];
```

Generated C++ (without `FrameGuard`):

```cpp
([&]() {
    vox::List<int> _vox_comp_res;
    auto&& __vox_coll_0 = Seq();
    auto __vox_it_storage_0 = vox::vox_with_object(__vox_coll_0)._begin_();
    auto&& __vox_it_0 = vox::vox_with_object(__vox_it_storage_0);
    for (; !__vox_it_0._done_(); __vox_it_0._next_()) {
        auto&& v = __vox_it_0._current_();
        _vox_comp_res.add((v * 2));
    }
    return _vox_comp_res;
})()
```

The result list is of course built; laziness refers to the **input** being pulled one item at a time instead of first collecting it into a list. A failed `while` truncation condition executes `break` and does not call `_next_()`.

## 5. Signature Checks

Iterator protocol signatures are checked at the class definition and report Vox `TypeException` when invalid:

- `_begin_()`: 0 parameters, returns a non-`void` iterator object
- `_done_()`: 0 parameters, returns `bool`
- `_current_()`: 0 parameters, returns non-`void`
- `_next_()`: 0 parameters, returns `void`

For the complete magic-method signature and parameter rules, see [Magic Methods](<Magic Methods.md>).
