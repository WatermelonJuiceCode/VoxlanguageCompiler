# 2.5.1+ Update: List API Additions

Vox 2.5.1+ adds common collection helpers to `List<T>`; `FinalList<T>` inherits them as well.

| Method | Purpose |
|---|---|
| `extend(other)` | Append all elements from another list in place; supports `a.extend(a)` |
| `any(predicate)` | Return `true` if any element satisfies the predicate; `any()` uses Vox truthiness |
| `all(predicate)` | Return `true` if every element satisfies the predicate; `all()` uses truthiness |
| `each(callback)` | Visit elements; callback may take `(element)` or `(index, element)` |
| `map(callback)` | Return a new list of callback results; original unchanged |
| `swap(i, j)` | Swap two elements by index, supporting negative indices |
| `swap(otherList)` | Swap the complete contents of two lists |
| `pop()` | Remove and return the last element |
| `pop(index)` | Remove and return the element at index, supporting negative indices |

## Example

```vox
using Code;

List<int> xs = [1, 2, 3];
bool(int) isTwo = bool(int x) => x == 2;
bool(int) isPositive = bool(int x) => x > 0;
xs.any(isTwo);       // true
xs.all(isPositive);  // true
xs.any();            // no-arg truthiness
xs.all();

int total = 0;
void(int) addTotal = void(int x) => ref { total = total + x; };
xs.each(addTotal);   // total == 6

int(int) twice = int(int x) => x * 2;
List<int> doubled = xs.map(twice); // [2, 4, 6]
List<int> more = [7, 8];
xs.extend(more);
xs.swap(0, 4);
int last = xs.pop();
int first = xs.pop(0);
```

## Cautions

- Prefer explicitly typed function variables (`bool(int)`, etc.) for callbacks. An untyped `(x) => ...` lambda uses `any` parameters/returns, which some numeric operators reject.
- No-arg `any()`/`all()` use Vox truthiness; predicate forms use the callback result.
- Empty list: `any` returns `false`, `all` returns `true`.
- `swap(i, j)` supports negative indices and throws `IndexOutException` when out of range.
- `pop()` on an empty list throws `IndexOutException`.
- `extend`, `swap`, `pop` mutate the list; `map` and `slice` return new lists.
- `FinalList<T>` inherits these methods; `map` currently returns a normal `List<R>`.

## Verification

- Added 19 List API assertions to `test-104.v`; it now reports `ALL PASS: 241 tests`.
- Full regression: `PASS 138/138`.

See [Built-in Type APIs · List](../Built-in%20Type%20APIs/List.md) and [Common List Methods](../Some%20Syntax/Common%20List%20Methods.md) for the complete API.
