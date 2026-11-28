# Slicing

Slicing is used to extract a contiguous or step-spaced segment from a `List` or `string`.

Basic syntax:

```
object[start:end:step]
```

Where:

- `start`: start index, inclusive
- `end`: end index, exclusive
- `step`: increment per move, defaults to `1`
- `start`, `end`, and `step` are all optional.

## List Slicing

```
List<int> numbers = [0, 1, 2, 3, 4, 5];

Debug.log(numbers[1:4]);  // [1, 2, 3]
Debug.log(numbers[:3]);   // [0, 1, 2]
Debug.log(numbers[3:]);   // [3, 4, 5]
Debug.log(numbers[:]);    // [0, 1, 2, 3, 4, 5]
```

Note that the end index is excluded from the result:

```
numbers[1:4]
```

This fetches elements at indices `1`, `2`, `3`; the element at index `4` is not included.

Slicing produces a new `List` and does not modify the original list:

```
List<int> numbers = [1, 2, 3, 4];

List<int> part = numbers[1:3];
// part == [2, 3]
// numbers remains [1, 2, 3, 4]
```

## Step

You can specify the step with the third parameter:

```
List<int> numbers = [0, 1, 2, 3, 4, 5];

Debug.log(numbers[::2]);  // [0, 2, 4]
Debug.log(numbers[1::2]); // [1, 3, 5]
```

A negative step slices backward from the tail:

```
List<int> numbers = [0, 1, 2, 3, 4, 5];

Debug.log(numbers[::-1]); // [5, 4, 3, 2, 1, 0]
Debug.log(numbers[4:1:-1]); // [4, 3, 2]
```

## String Slicing

Strings also support slicing:

```
string text = "Hello";

Debug.log(text[1:4]);  // ell
Debug.log(text[:2]);   // He
Debug.log(text[2:]);   // llo
Debug.log(text[::-1]); // olleH
```

String slicing in Vox operates on UTF-8 characters, not raw underlying bytes.
Example:

```
string text = "你好，Vox";

Debug.log(text[0]);    // 你
Debug.log(text[:2]);   // 你好
```

Each Chinese character counts as one character position and will not be split into garbled bytes.

## CLI Argument Example

The snippet below slices out all arguments following `print`:

```
List<string> command = ["print", "Hello", "World!"];

List<string> args = command[1:];
Debug.log(args); // [Hello, World!]
```

`command[1:]` retains the type `List<string>`.
To join these arguments into one whitespace-separated string, use `join`:

```
Debug.log(command[1:].join(" "));
// Hello World!
```

Do NOT write this:

```
Debug.log((string)(command[1:]));
```

This merely casts the whole list to string and preserves list formatting:

```
[Hello, World!]
```

## Negative Indices

Slicing for `List` and `string` supports negative positions:

```
List<int> numbers = [0, 1, 2, 3, 4];

Debug.log(numbers[-1]);    // 4
Debug.log(numbers[-3:]);   // [2, 3, 4]
Debug.log(numbers[:-1]);   // [0, 1, 2, 3]
```

Negative offsets count backward from the end:

```
-1      last element
-2      second-last element
-3      third-last element
```

## Empty Slice

If the range matches no elements, the result is an empty container instead of throwing an exception:

```
List<int> numbers = [1, 2, 3];

Debug.log(numbers[2:2]); // []
Debug.log(numbers[5:]);  // []
```

Same behavior applies to strings:

```
string text = "Vox";

Debug.log(text[2:2]); // ""
Debug.log(text[5:]);  // ""
```

## Step Cannot Be Zero

A step of `0` is invalid and triggers a runtime exception:

```
numbers[::0]; // error
```

Do not pass `0` as the third slicing parameter.

## Slicing vs Normal Indexing

Normal indexing retrieves a single element:

```
numbers[1]       // an int
text[1]          // one character
```

Slicing retrieves a segment:

```
numbers[1:3]     // a List<int>
text[1:3]        // a string
```

They have different types and cannot be used interchangeably:

```
int x = numbers[1];           // valid
List<int> part = numbers[1:3]; // valid
```

## Tuple Caveats

A `tuple` is not a dynamic resizable list. It only supports access via compile-time constant indices:

```
tuple[int, string, bool] data = (100, "Alice", true);

Debug.log(data[0]); // 100
Debug.log(data[1]); // Alice
```

Tuple indices must be compile-time constants:

```
int index = 1;

// data[index]; // error
```

You cannot index tuples with variables, since elements at different positions may have distinct types.

If you need dynamic indexing, slicing, `foreach`, `add`, or `remove`, convert the tuple to a `List` first:

```
tuple[int, int, int] data = (10, 20, 30);

List<int> numbers = (List<int>)data;
Debug.log(numbers[1:]); // [20, 30]
```

If the tuple contains heterogeneously typed elements, cast to `List<any>`:

```
tuple[int, string, bool] data = (10, "Vox", true);

List<any> values = (List<any>)data;
Debug.log(values); // [10, Vox, true]
```

After conversion, static type information for tuple elements is lost, and `any` carries higher runtime overhead. Prefer concrete `List<T>` when element types are known.

## Summary

```
items[start:end:step]
```

Common patterns:

```
items[1:4]    // from index 1 up to (but not including) 4
items[:3]     // start up to index 2
items[3:]     // index 3 to the end
items[:]      // full copy
items[::2]    // every second element
items[::-1]   // reverse order
items[-2:]    // last two elements
```

Three key rules:

1. The `end` index is exclusive.
2. `List` slicing yields a new `List`; `string` slicing yields a new `string`.
3. Tuples only accept constant indices and cannot be dy