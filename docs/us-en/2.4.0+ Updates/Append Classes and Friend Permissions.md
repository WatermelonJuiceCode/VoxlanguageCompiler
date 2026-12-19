# Append Classes and Friend Permissions (2.4.0)

## 1. Same-name Append methods

Appending the same method name with the **same signature** in one file or across imported files is a compile error:

```vox
CanAppend class Player { }
Append class Player { void heal(int amount) { } }
Append class Player { void heal(int amount) { } }
```

```text
NameException: Append method 'Player.heal()' with the same signature is already defined
```

A signature is determined by the method name and parameter types only — parameter names, bodies, return types and the defining file do not participate. `void heal(int x)` and `void heal(int y)` are duplicates; `void heal(int)` and `int heal(int)` are also duplicates. Different parameter types are allowed overloads:

```vox
Append class Player { void heal(int amount) { } }
Append class Player { void heal(string reason) { } }

Player p = new Player();
p.heal(10);
p.heal("potion");
```

Append cannot override an original method and cannot declare fields, constructors, destructors or signals.

## 2. friend permissions

```vox
friend hp, getAString; // default: read, write
```

Per-member or per-Append-method permissions:

```vox
CanAppend class Player {
    friend hp : read;
    private int hp = 100;

    friend mp : write;
    private int mp = 50;
}
```

- `friend hp : read;` — read only;
- `friend hp : write;` — write only;
- `friend hp : read, write;` — both;
- `friend hp;` — both (default);
- `friend heal;` — the `heal` Append method may read/write all host members (legacy behavior).

Wildcard permissions override specific ones:

```vox
friend * : read;        // all Append methods read-only
friend * : read, write; // all read/write (default)
friend * : write;       // all write-only
```

Checks are compile-time and cover expression contexts:

```vox
Append class Player {
    void damage() { other.hp = 0; } // read-only -> error
    int leak(int tempVar) {
        return (tempVar = 10; other.mp); // write-only read -> error
    }
}
```

`friend * : write;` also rejects reads; `friend * : read;` also rejects writes.

## 3. CanAppend fields and reactive values

CanAppend may declare initialized fields:

```vox
CanAppend class Player {
    public string name = "Vox";
    private int hp = 100;
    private int level = (int base = 1; base + 2);
}
```

Append blocks cannot add fields.

### @reactive fields

```vox
CanAppend class Player {
    friend hp;
    @reactive private int hp = 100;
}

Append class Player {
    public void watch() {
        other.hp.onChange((value) => {
            Debug.log($"hp -> {value}");
        });
    }
    public void heal(int amount) {
        other.hp = other.hp + amount;
    }
}

Player p = new Player();
p.watch();
p.heal(10);
```

Output:

```text
hp -> 110
```

Assignments through `other.hp = ...` trigger the host field's `Reactive::operator=` and invoke callbacks registered by `onChange` in registration order. Listeners are owned by the host instance's Reactive field; destroying the host destroys the subscriptions.

`onChange` is a read operation. With `friend hp : write;` or `friend * : write;` subscribing is rejected; use default `friend hp;` or `friend hp : read;`. Write-only still permits assignment and trigger of already-registered listeners.


## 4. read / write are not keywords

`read` and `write` are contextual identifiers, recognized only after `:` in a `friend` declaration. They remain valid variable, parameter and function names elsewhere:

```vox
using Code;

int read = 1;
int write = 2;

void readValue(int read) {
    Debug.log(read, write);
}
```
