# delete and other

## delete self / self._del_()

Classes defining `_del_` can now end an object immediately inside a method:

```vox
class Node {
    public int id;
    public self _init_(int id) { self.id = id; }
    public void _del_() { Debug.log("deleted ", self.id); }
    public void kill() {
        delete self;
        Debug.log("after delete");
    }
}
```

`delete self;` immediately runs `_del_` once. The later automatic destructor will not run user cleanup a second time. Calling `self._del_()` directly uses the same one-shot guard, so either spelling is safe.

## delete a variable

For shared-owned classes with `_del_`, a variable, field or list element can also be deleted:

```vox
Node n = new Node(7);
delete n;

// this reference is now null; accessing it throws NullReferenceException
Debug.log(n.id);
```

- `delete obj;` runs `_del_` once and resets that shared reference to null;
- other aliases (for example a shared_ptr copy inside a `List`) are not automatically removed from their lists;
- list-managed objects still need their list slot removed by the managing code (see the `dead` flag pattern below), or should keep only one owning reference;
- `delete self;` cannot reset the caller's shared_ptr; it runs `_del_` once and marks the object destroyed. Memory is freed when the last reference is released.

The target must be a class defining `_del_`. A value-type class without `_del_` cannot be manually deleted; the compiler reports a Vox `TypeException`, never a C++ error.

## Reusing a variable after delete

`delete n;` clears the reference currently stored in `n`. It does not remove the variable declaration from the current scope.

### Reassignment is allowed

```vox
Node n = new Node(1);
delete n;
n = new Node(2);   // OK: reuse the variable for a new object
Debug.log(n.id);   // 2
```

### Redeclaration in the same scope is not allowed

```vox
Node n = new Node(1);
delete n;
Node n = new Node(2);   // compile error
```

```text
NameException: variable 'n' is already declared in this scope
```

Use assignment to reuse the name, use a different name, or put the new declaration in a new scope.

## Must every class define `_del_`?

No. `_del_` is optional. Define it only when cleanup is required or when shared-reference semantics are desired.

### Classes without `_del_`

Plain classes have value semantics: copying creates an object-value copy, and storage is freed automatically when it leaves scope. They cannot be manually `delete`d, and they do not need `_del_`.

```vox
class Position {
    public int x = 0;
    public int y = 0;
}
```

Data classes, structs and lightweight values usually need no `_del_` at all. Do not add an empty `_del_` just for appearance: defining it changes the class to shared-reference semantics (`shared_ptr`).

### When to define `_del_`

- The object owns an external resource that must be released: file handle, image/window resource, network connection, native handle, manually allocated memory;
- The object must unregister itself from a global list, signal subscription or event listener;
- Cleanup must run when the last user releases the object;
- Several variables should share the same object (reference semantics).

When `_del_` is defined, the class uses reference-counted ownership: copies point to the same object, and the generated C++ destructor calls `_del_` once when the last reference disappears.

### What goes in the `_del_` body

`_del_` must be `void`, take no parameters, and release only resources owned by this object. It should tolerate being called more than once (compiler supplies a one-shot guard):

```vox
class Resource {
    private int handle = 0;

    public self _init_() {
        self.handle = openResource();   // illustrative: acquire an external resource
    }

    public void _del_() {
        if (self.handle == 0) return;
        closeResource(self.handle);     // release only this object's resource
        self.handle = 0;                // mark the handle invalid after cleanup
    }
}
```

Recommended:

- Close/free handles owned by this instance;
- Set fields to `null`/`0` after cleanup so repeated cleanup is harmless;
- If the object must leave a list, remove it by index from the managing code; do not assume `list.remove(self)` is available from `_del_`;
- Do not `delete` objects you do not own and do not recursively `delete self` inside `_del_`; the guard prevents duplicate cleanup but it is unnecessary;
- Do not raise exceptions from `_del_`; throwing during destruction is unsafe;
- Once resource release is in `_del_`, no separate manual cleanup is required after calling it.

## delete obj.field and delete list[i]

`delete` accepts a variable, field, list element, or nested combination:

```vox
delete n;                 // variable
delete holder.node;       // field
delete bullets[0];        // List / FinalList element
delete holder.items[0].node;
```

### List<T> element

`List<T>` indexing returns a mutable reference. `delete bullets[i];` runs the target's `_del_` once, then resets the slot to `null`; reading `bullets[i]` afterward gives a null reference.

### FinalList<T> element

`FinalList<T>` does not allow mutating its elements, so `delete finalList[i];` cannot reset the slot to null. It still calls that element's `_del_` once and marks the object destroyed; the slot keeps the reference, so do not use it afterward. Releasing the last reference will not call `_del_` again.

### obj.field

A non-const field is reset to null:

```vox
class Holder {
    public Node node;
}
Holder h = new Holder();
h.node = new Node(5);
delete h.node;      // prints del 5; h.node becomes null
```

The target's class must still define `_del_`; plain value classes cannot be deleted.

## How should Bullet write `_del_`?

`Bullet` only holds a `Position` and a `double`; it owns no file, window, network or native resource. With value management it does not need `_del_` at all.

If it needs `delete self;` or shared-reference identity, it must define `_del_`. A minimal version can just set a flag:

```vox
class Bullet {
    public bool dead = false;
    private Position position;
    private double speed;

    public self _init_(Position position, double speed) {
        self.position = position;
        self.speed = speed;
    }

    public void _del_() {
        // Bullet owns no external resource.
        self.dead = true;
    }

    private void forward(double dt) {
        if (self.position.y < -30) {
            self.position.y -= self.speed * dt;
        } else {}
        if (self.position.y > 600) {   // illustrative off-screen test
            delete self;
        }
    }
}
```

If bullets live in a list, add a `dead` flag; `delete self;` only runs `_del_` and cannot remove arbitrary list slots by itself. The manager removes by index:

```vox
List<Bullet> bullets = [new Bullet(pos, 200.0)];

for (int i = bullets.size() - 1; i >= 0; i--) {
    if (bullets[i].dead) {
        bullets.remove(i);
    } else {
        bullets[i].update(canvas, dt);
    }
}
```

`delete self;` sets `dead = true`; the next manager loop removes the slot. When the last reference then goes away, the C++ destructor calls `_del_` but the one-shot guard prevents repeated cleanup.

## `bullets.add(self)` in `_init_` and `bullets.remove(self)` in `_del_`

For shared-owned classes (classes defining `_del_`), passing `self` as a call argument is automatically converted to the object's `shared_ptr`:

```vox
class Bullet {
    public Position position;
    private double speed;

    public self _init_(Position position, double speed) {
        self.position = position;
        self.speed = speed;
        bullets.add(self);       // self -> shared_ptr<Bullet>
    }

    public void _del_() {
        bullets.remove(self);    // self -> shared_ptr<Bullet>
    }

    public bool _eq_(Bullet other) const {
        return self.position.x == other.position.x &&
               self.position.y == other.position.y;
    }

    private void forward(double dt) {
        if (self.position.y < -30) {
            delete self;         // runs _del_, which removes self from bullets
        }
    }
}

Bullet[] bullets = [];
```

- During `_init_` construction is not finished yet; `bullets.add(self)` uses a non-owning alias, while the variable stays the owner of the object;
- In `_del_`, `bullets.remove(self)` matches and removes itself using `_eq_`;
- `Bullet[]` is shorthand for `List<Bullet>`;
- The global `bullets` may be declared after `class Bullet`; class methods can still reference it;
- A `BulletManager` class and `Bullet` may reference each other (`BulletManager` holds `Bullet[]`, while `Bullet._init_`/`_del_` call `bulletManager.add(self)`/`remove(self)`); methods of cyclic classes are emitted after all class definitions.
- A `foreach` over a list of shared-class elements iterates a snapshot; `bullet.update()` calling `delete self` and `_del_` removing self from the original list is safe;
- `delete self` runs `_del_` immediately. If an object disappears in the same frame it was added, check whether the `if` condition in `forward()` is inverted: `self.position.y < -30` is off-screen and should take the `delete self` branch, not the movement branch.

`List.remove(value)` requires the element class to define `_eq_`. Without `_eq_`, store an index and use `bullets.remove(index)`, or use the `dead` flag and manager-loop pattern above.

## other is contextual to Append

`other` is now a contextual keyword:

- inside an `Append class` method body, `other` is the host object;
- everywhere else it is a normal identifier and may be used as a variable, parameter or field name.

```vox
int other = 3;
void show(int other) { Debug.log(other); }

class Box {
    public int other = 7;
    public int get() { return self.other; }
}
```
