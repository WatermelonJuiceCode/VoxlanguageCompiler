# Inheritance, Multiple Inheritance, `self` and `super`

This page describes the actual behavior of the Vox 2.5.0 compiler. Vox now supports multiple user-class base classes, as well as mixing classes and `interface` bases.

## 1. Multiple inheritance

```vox
using Code;
class Father { public void say() { Debug.log("I am father"); } }
class Mother { public void say() { Debug.log("I am mother"); } }

class Son(Father, Mother) {
    public void fatherSay() {
        super(Father).say();
        super(Mother).say();
    }
}
Son s = new Son();
s.fatherSay(); // I am father / I am mother
```

- `class Child(Base)` is single inheritance; `class Child(Father, Mother)` inherits multiple user classes.
- Existing `interface` syntax is retained; interface methods still have no body.
- Every direct class base participates in type compatibility, so `Father f = new Son();` and `Mother m = new Son();` both work. Duplicate direct bases are not allowed.

## 2. `self`

- `self` is available only in class methods and is the current object.
- Member lookup on `self` currently checks the members declared by the **current class itself** (including its own private members). Parent members are not automatically added.
- Inside `Child`, a member declared only on `Base` cannot be called as `self.baseMethod()`; the error is `NameException: class 'Child' has no member named 'baseMethod'`. Use `super.baseMethod()` (single inheritance) or `super(Base).baseMethod()` (explicit direct base).
- Virtual methods called through `self` dispatch by the runtime object: `Base.who()` using `self.name()` calls `Child.name()` when the actual object is a `Child`.
- Fields are not virtual. If `Child` declares a field with the same name, `self.field` in `Child` is `Child`'s field and `super.field` / `super(Base).field` is the base field. A parent method cannot use `self.childOnly` for a child-only field.

## 3. `super`

### Single inheritance

With exactly one user-class base, `super.member` is allowed: fields can be read/written (`super.pub = 5`) and methods called. `super.name()` is a non-virtual call to the parent's own implementation, even if `Child` overrides `name()`. After `super.who()` enters the parent method, virtual calls made through `self` inside it still dispatch to child overrides.

`super` can also be used as a direct-parent-typed expression (`Base b = super;` in a child method, referring to the same current object).

### Multiple inheritance: specify the direct base

With multiple user-class bases, plain `super.say()` is a compile error:

```text
SyntaxException: 'super' is ambiguous: class 'Son' has multiple base classes; use super(BaseName).member
```

Use:

```vox
super(Father).say(); // Father's own declaration
super(Mother).say(); // Mother's own declaration
```

- The argument must be a class listed as a **direct** base of the current class. Otherwise: `NameException: super(Base): 'Base' is not a direct base class of 'Son'`.
- `super(Father).member` reads/writes/calls `Father`'s own member only; `Mother`'s same-named member is not involved. Explicit `super(Base).member` is also allowed when there is only one class base.
- An interface cannot be the implementation target `super(IFoo)`.
- Chained `super.super.xxx` and `super(A).super(B)` are not supported; only current class → direct base.
- Member checking for `super(Base)` currently looks only at `Base`'s own declarations. If a member is declared only on a grandparent and not redeclared on the direct parent, the compiler reports `base class 'Base' has no member named '...'`; forward it through a method in the direct parent.
- A parent's `private` members cannot be accessed directly through `super`; use a public parent method. (The error may currently come from the generated C++ private check.)

## 4. Diamonds and automatic C++ virtual inheritance

```vox
class Root { public int count = 0; public void inc() { self.count = self.count + 1; } public int get() { return self.count; } }
class Left(Root) { public void incLeft() { super.inc(); } public int leftCount() { return super.get(); } }
class Right(Root) { public void incRight() { super.inc(); } public int rightCount() { return super.get(); } }
class Diamond(Left, Right) {
    public void touch() {
        super(Left).incLeft();
        super(Right).incRight();
        Debug.log(super(Left).leftCount(), super(Right).rightCount()); // 2 2
    }
}
```

When an ancestor is reached more than once through different inheritance paths, the compiler automatically emits the relevant edges as C++ `virtual public` inheritance. No user-written `virtual` is needed. `Diamond` therefore has one shared `Root` subobject: modifying `Root.count` through `Left` and `Right` yields `2` on both sides, not two independent copies.

The virtual base is constructed once and destroyed once by the most-derived class (standard C++ virtual-base semantics). Only duplicated ancestors are made virtual; ordinary single inheritance is unchanged, and interfaces already use virtual inheritance. When two bases have the same method, choose a side explicitly with `super(Left).m()` / `super(Right).m()`. Upcasts such as `Left l = new Diamond();` check every base path; implicit downcasts (`Diamond d = new Father();`) are still rejected.

## 5. Variable type versus instantiated type

```vox
class Father { public string name() { return "Father"; } }
class Son(Father) { override string name() { return "Son"; } }
Father v = new Son();   // OK
Debug.log(v.name());    // Son
// Son bad = new Father(); // TypeException: cannot assign 'Father' to 'Son'
```

Upcasting is allowed; `v` has static type `Father`, so only `Father`-visible members can be accessed through `v`, but virtual calls dispatch by the runtime `Son` object. There is no implicit downcast; use a `Son`-typed variable for `Son`-only members.

## 6. Interfaces and conflicting imported class/interface names

`interface` works as before: `interface Shape { int area(); }`, `class Rect(Shape) { public int area() { ... } }`. Interfaces remain virtual bases and existing interface tests continue to pass.

Class and interface names in the same namespace cannot be identical. The compiler identifies symbols by fully-qualified names including their module path. If current-file declarations, wildcard imports (`using X.*;` / `from X using *;`) or named imports (`from X using Name;`) bring a class/interface with the same short name from different sources, the compiler raises a duplicate-name error rather than silently choosing one.

Rename the earlier imported symbol with an alias **before** the conflicting import:

```vox
using Code;
from a using Entity;    // import a's Entity
using Entity = AEntity; // rename a's Entity to AEntity, freeing the short name Entity
from b using Entity;    // import b's Entity
AEntity a = new AEntity();
Entity b = new Entity();
Debug.log(a.who(), b.who()); // A B
```

In this imported-type alias case, `using Entity = AEntity;` binds `AEntity` to `a.Entity` and releases the short name `Entity` for the later import. The same works for wildcard imports: `from a using *; using Entity = AEntity; from b using Entity;`. The alias must come before the conflicting import, and its new name must not itself clash with a visible name. `super(AEntity)` is resolved through the same type/alias resolution and must still name a direct base class.

## 7. Current limitations / cautions

1. Member lookup currently checks only members declared by the current class. Use `super(...)` in a child method or a parent-typed variable to call parent implementations.
2. `super` names only a **direct** parent; deeper reuse must be forwarded by a parent method. `super.super` and `super(A).super(B)` are not supported.
3. With multiple user-class bases, plain `super.member` is always an ambiguity error; use `super(Base).member`.
4. Automatic diamond virtual inheritance gives one shared duplicate ancestor subobject, per C++ virtual-inheritance semantics. If independent copies are needed, use separate classes or composition instead of a diamond.
5. Conflicting class/interface short names from imports must be resolved with an alias; alias frees the **short name**, while the original type still points to its fully-qualified module symbol.
