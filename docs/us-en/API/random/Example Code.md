# random Example Code

[`Code.random`](random.md) provides a deterministic xorshift32 pseudo-random generator, `random.Random`. The module has no top-level functions or constants; `Random.now()` is a static factory on the class. The same seed always produces the same sequence — useful for tests, procedural generation and game logic — but it is **not cryptographically secure**.

## Import

```vox
using Code;
using Code.random;

random.Random rng = new random.Random(20261128);
Debug.log(rng.next(100));
```

Both `Code.random` and `Code.math` export a class named `Random` (the one in `Code.math` is an LCG with a different API). When both modules are imported, always write the qualified `random.Random` / `math.Random`.

## Minimal Runnable Example

```vox
using Code;
using Code.random;

random.Random rng = new random.Random(20261128);

Debug.log("next(100) = ", rng.next(100));             // [0, 100)
Debug.log("range(1, 6) = ", rng.range(1, 6));         // [1, 6]
Debug.log("nextBool = ", rng.nextBool());
Debug.log("nextDouble = ", rng.nextDouble());         // [0, 1)
Debug.log("nextDoubleClosed = ", rng.nextDoubleClosed()); // [0, 1]
Debug.log("rangeDouble = ", rng.rangeDouble(0.0, 1.0));   // [0, 1)
```

Save the code as a `.v` file and run it with `vox run <file name>`.

## Creating a Generator: Constructor and now()

```vox
using Code;
using Code.random;

random.Random seeded = new random.Random(42);   // the seed is a uint32
random.Random same = new random.Random(42);
random.Random fresh = random.Random.now();      // seeded from the current millisecond clock

// Seed 0 is silently changed to 1, so 0 and 1 start from the same state
random.Random zeroSeed = new random.Random(0);
random.Random oneSeed = new random.Random(1);

Debug.log(seeded.next(100) == same.next(100));     // true
Debug.log(zeroSeed.next(100) == oneSeed.next(100)); // true
Debug.log(fresh.next(100));                       // [0, 100)
```

`new random.Random(uint32 seed)` takes a seed; there is no no-argument constructor. `random.Random.now()` truncates the millisecond timestamp from `time.now()` to `uint32` as the seed, so two instances created in the same millisecond get the same sequence.

## Integers and Booleans

```vox
using Code;
using Code.random;

random.Random rng = new random.Random(12345);

int index = rng.next(52);        // [0, 52), a card index
int dice = rng.range(1, 6);      // [1, 6], both ends included
bool coin = rng.nextBool();      // true / false

Debug.log(index, dice, coin);

// Edge inputs do not throw
Debug.log(rng.next(0));          // 0
Debug.log(rng.next(-5));         // 0
Debug.log(rng.range(10, 1));     // 10 (returns lo when hi <= lo)
```

`next(int n)` is half-open `[0, n)`; `range(int min, int max)` is the closed `[min, max]`; `nextBool()` takes the lowest bit of one output.

## Floating-Point Draws

```vox
using Code;
using Code.random;

random.Random rng = new random.Random(2026);

double p = rng.nextDouble();               // [0, 1), 23 bits of precision
double closed = rng.nextDoubleClosed();    // [0, 1], may return 1.0
double hp = rng.rangeDouble(50.0, 100.0);  // [50.0, 100.0)

Debug.log(p, closed, hp);
Debug.log(rng.rangeDouble(1.0, 1.0));      // 1.0 (returns lo when hi <= lo)

// A 25% probability check
if (rng.nextDouble() < 0.25) {
    Debug.log("critical hit");
}
```

`rangeDouble(double lo, double hi)` is `lo + nextDouble() * (hi - lo)`, so the upper bound `hi` is excluded; when you need the upper bound reachable, map `nextDoubleClosed()` yourself.

## Determinism and Replay

```vox
using Code;
using Code.random;

random.Random a = new random.Random(7);
random.Random b = new random.Random(7);

Debug.log(a.next(1000) == b.next(1000));   // true
Debug.log(a.next(1000) == b.next(1000));   // true, both sequences advance in step
```

The generator has a single 32-bit state and only moves forward. To replay the same numbers, create a new instance with the same seed. Log the seed when a test fails and the next run can reproduce the same data.

## Common Recipes

```vox
using Code;
using Code.random;

random.Random rng = new random.Random(2026);

// Pick a random element from a list
List<string> names = ["alice", "bob", "carol"];
string pick = names[rng.next(names.size())];
Debug.log(pick);

// Fisher–Yates shuffle
List<int> deck = [1, 2, 3, 4, 5];
int i = deck.size() - 1;
while (i > 0) {
    int j = rng.range(0, i);   // 0..i, both ends included
    int tmp = deck[i];
    deck[i] = deck[j];
    deck[j] = tmp;
    i = i - 1;
}
Debug.log(deck.size());
```

Use a separate instance per concern (map generation, combat rolls, loot) so that adding one extra roll does not change every later result.

## Implementation and Uniformity

The generator holds one 32-bit state and applies the classic xorshift32:

```text
x ^= x << 13
x ^= x >> 17
x ^= x << 5
```

- `next(n)` is implemented as `nextU32() % n`. When `n` does not divide 2³² there is slight modulo bias (low values are marginally favoured). That is fine for dice, loot and test data; for high-precision simulation, map `nextDouble()` yourself.
- `nextDouble()` keeps the top 23 bits and divides by `2^23` (granularity about `1/8388608`); `nextDoubleClosed()` keeps 24 bits and divides by `2^24 - 1`, so it can return 1.0. Neither gives full 53-bit double precision; combine two draws if you need more.
- There is no rewind; the state only moves forward.

## Summary

### Typical Workflow

1. Add `using Code; using Code.random;`, then create `random.Random rng = new random.Random(seed);`; use `random.Random.now()` when every run should differ.
2. For integers use `next(n)` or `range(min, max)`; for booleans use `nextBool()`; for doubles use `nextDouble()` / `nextDoubleClosed()` / `rangeDouble(lo, hi)`.
3. Pass `rng` as an argument to functions that need randomness; do not re-seed independently in each function.
4. Record the seed when a test fails; create a fresh instance with that seed to replay.

### Choosing What to Use

- `next(n)`: half-open `[0, n)`; `range(min, max)`: **both ends included** `[min, max]`.
- `nextDouble()`: half-open `[0, 1)`; `nextDoubleClosed()`: closed `[0, 1]`; `rangeDouble(lo, hi)`: half-open `[lo, hi)`.
- `Random.now()` suits games that should differ per run; a fixed-seed constructor suits tests and reproducible content generation.
- `math.Random` is a different class (LCG, different API); qualify the name when both modules are imported.

### Cautions

- **There is no global generator**: create an instance once and store/pass it, otherwise every call site re-seeds and repeats the same numbers.
- **Seed 0 becomes 1**: the xorshift state must not be all zero.
- **Not thread-safe**: the state is a plain field; give each thread its own instance.
- **Not cryptographically secure**: the output is predictable; never use it for keys, tokens or other security purposes.
- **Mind the intervals**: `next` and `rangeDouble` are half-open, `range` is closed; `next(0)` and `next(-5)` return 0, `range(10, 1)` returns 10.
- **`rangeDouble` does not validate the bound order**: `rangeDouble(1.0, 1.0)` returns 1.0; callers should keep `lo < hi`.
- **`Random.now()` has millisecond granularity**: two instances created in the same millisecond produce the same sequence.

### Convenience Random Choices

```vox
using Code;
using Code.random;

random.Random rng = new random.Random(42);
if (rng.chance(0.25)) { Debug.log("trigger"); }
List<double> weights = [1.0, 2.0, 1.0];
int idx = rng.weightedIndex(weights);
List<int> shuffled = rng.shuffledInts([1, 2, 3, 4]);
```
