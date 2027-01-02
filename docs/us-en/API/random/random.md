# Random Numbers (random.v)

`Code.random` ships a tiny xorshift32 pseudo-random generator named `Random`. It is deterministic — the same seed always yields the same sequence — which makes it great for tests, procedural generation and game logic. It is **not** cryptographically secure; never use it for keys or tokens.

```vox
using Code;
using Code.random;
```

## 1. Minimal Example

```vox
using Code;
using Code.random;

random.Random rng = new random.Random(20261128);

Debug.log("next(100) = ", rng.next(100));       // [0, 100)
Debug.log("range(1, 6) = ", rng.range(1, 6));   // [1, 6], a dice roll
Debug.log("bool = ", rng.nextBool());
Debug.log("double = ", rng.nextDouble());       // [0, 1)

// Seed from the clock: a different sequence on every run
random.Random fresh = random.Random.now();
Debug.log("rangeDouble = ", fresh.rangeDouble(0.0, 1.0));
```

## 2. `random.Random`

| Member | Description |
| --- | --- |
| `new random.Random(uint32 seed)` | Seed the generator; a seed of `0` becomes `1` |
| `random.Random.now()` | Static factory seeded from the current millisecond clock |
| `next(int n)` | Integer in `[0, n)`; returns `0` when `n <= 0` |
| `range(int min, int max)` | Integer in `[min, max]`, **both ends included** |
| `nextBool()` | Random `true` / `false` |
| `nextDouble()` | `double` in `[0, 1)` with 23 bits of precision |
| `nextDoubleClosed()` | `double` in `[0, 1]`, both ends reachable |
| `rangeDouble(double lo, double hi)` | `double` in `[lo, hi)`; returns `lo` when `hi <= lo` |
| `chance(double probability)` | Return `true` with the given probability; `<= 0` always false, `>= 1` always true |
| `weightedIndex(List<double> weights)` | Pick an index proportional to weight; `-1` for empty/all-zero weights, `ValueException` for negative or NaN weights |
| `shuffledInts(List<int> values)` | Return a shuffled copy of an int list (Fisher-Yates, input unchanged) |
| `shuffledStrings(List<string> values)` | Return a shuffled copy of a string list (Fisher-Yates, input unchanged) |

```vox
random.Random rng = new random.Random(12345);

int dice  = rng.range(1, 6);      // 1..6
int index = rng.next(52);         // 0..51
bool coin = rng.nextBool();
double p  = rng.nextDouble();     // 0 <= p < 1
```

## 3. Determinism

The generator holds a single 32-bit state and applies the classic xorshift32 steps:

```text
x ^= x << 13
x ^= x >> 17
x ^= x << 5
```

As a consequence:

- `new random.Random(42)` produces exactly the same sequence on every machine and platform;
- `Random.now()` simply truncates `time.now()` (milliseconds) to `uint32`, so two generators created within the same millisecond see the same sequence;
- the state only moves forward — there is no rewind, so to replay a sequence create a new instance with the same seed.

## 4. Uniformity and Modulo Bias

`next(n)` is implemented as `nextU32() % n`. When `n` does not divide 2³² there is a slight **modulo bias** (low values are marginally favoured). That is irrelevant for dice, loot tables and test data; for serious Monte Carlo work, map `nextDouble()` yourself or use a better source.

`nextDouble()` keeps the top 23 bits and divides by `2^23` (about 1/8388608 granularity). `nextDoubleClosed()` keeps 24 bits and divides by `2^24 - 1`, so it can return `1.0`. Neither offers full 53-bit double precision; combine two draws if you need more.

## 5. Common Recipes

```vox
random.Random rng = new random.Random(2026);

// 1. Pick a random element
List<string> names = ["alice", "bob", "carol"];
string pick = names[rng.next(names.size())];

// 2. Probability check: 25% chance
if (rng.nextDouble() < 0.25) {
    Debug.log("critical hit");
}

// 3. Shuffle (Fisher–Yates)
List<int> deck = [1, 2, 3, 4, 5];
int i = deck.size() - 1;
while (i > 0) {
    int j = rng.range(0, i);
    int tmp = deck[i];
    deck[i] = deck[j];
    deck[j] = tmp;
    i = i - 1;
}
```

### Checking determinism

```vox
random.Random a = new random.Random(7);
random.Random b = new random.Random(7);
Debug.log(a.next(1000) == b.next(1000));   // true
Debug.log(a.next(1000) == b.next(1000));   // still true — the sequences advance in step
```

Fixed seeds make failures reproducible in tests; games usually prefer `Random.now()` so each session differs.

### Separate generators for separate purposes

Use one instance per concern (map generation, combat rolls, loot). If everything shares a single generator, adding one extra roll can change every later result. Instances are independent: different seeds give different sequences.

### Mapping `[0, 1)` onto any range

Reusing the `rng` from above:

```vox
double hp    = 50.0 + rng.nextDouble() * 50.0;   // [50.0, 100.0)
double speed = 0.8 + rng.nextDouble() * 0.4;     // [0.8, 1.2)
```

Use `nextDoubleClosed()` (which returns `[0, 1]`) when the upper bound must be reachable, or call `rangeDouble(lo, hi)` directly.

### Reproducible test data

```vox
random.Random data = new random.Random(42);
List<int> values = [];
int i = 0;
while (i < 10) {
    values.add(data.range(0, 100));
    i = i + 1;
}
// As long as the seed stays 42, these ten numbers never change
```

Log the seed on failure and you can replay the exact same data next run.

## 6. Pitfalls

1. **There is no global generator** — create an instance once and pass it around, otherwise every call site re-seeds.
2. **Seed 0 is illegal** — xorshift cannot run with an all-zero state, so the constructor silently turns `0` into `1`.
3. **Not thread-safe** — the state is a plain field; sharing one instance across threads corrupts the sequence. Give each thread its own instance (ideally with a different seed).
4. **Not cryptographically secure** — the output is predictable; never use it for security.
5. **Mind the interval** — `next(n)` is `[0, n)`, `range(min, max)` is closed `[min, max]`, and `rangeDouble` is again `[lo, hi)`.
6. **`math.Random` is a different class** — `Code.math` also exports a `Random` (linear congruential, different API). Qualify as `random.Random` / `math.Random` when both modules are imported.
7. **Edge inputs do not throw** — `next(0)` and `next(-5)` return `0`, `range(10, 1)` returns `10`, `rangeDouble(1.0, 1.0)` returns `1.0`.
