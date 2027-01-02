# Runtime Class Reflection (2.5.0)

In 2.5.0, `isHasAttr` is upgraded from a compile-time static check to **runtime class reflection**. The attribute name can be any string expression rather than a string literal, and the check follows the object's actual runtime class instead of the variable's declared static type.

## Dynamic isHasAttr

```vox
using Code;

class Base {
    public int baseField = 1;
}

class Derived(Base) {
    public int derivedField = 2;
    public void extra() {}
}

Base b = new Derived(); // the runtime object is Derived

Debug.log(isHasAttr(b, "baseField"));    // true
Debug.log(isHasAttr(b, "derivedField")); // true (runtime Derived)
Debug.log(isHasAttr(b, "extra"));        // true
```

The attribute name can come from a variable, parameter or loop:

```vox
string name = "derivedField";
Debug.log(isHasAttr(b, name)); // true

List<string> names = ["baseField", "derivedField", "missing"];
foreach (string attr; attr in names) {
    Debug.log(attr, isHasAttr(b, attr));
}

foreach (any obj; obj in [new Derived(), new Base()]) {
    Debug.log(typeof(obj), isHasAttr(obj, "derivedField"));
}
```

`isHasAttr` checks **public members only**: public fields and public methods. Inherited public members are included via the base-class chain. Private fields/methods are excluded, and compiler-generated `vox_type_name` / `vox_is_type` / `vox_reflect_has` are not business attributes. Public struct fields can be checked too.

Non-class values such as numbers, strings, `string`, `List` etc. return `false`, as do null references and null `shared_ptr`s. A non-string attribute name (anything other than `string` or `any`) is a Vox compile-time error.

## typeof and is also use the runtime class

Together with the reflection metadata, class objects, `shared_ptr<Base>` values and objects boxed into `any` report their actual runtime class:

```vox
Base b = new Derived();
any boxed = b;

Debug.log(typeof(b));       // Derived
Debug.log(b is Derived);    // true
Debug.log(b is Base);       // true
Debug.log(boxed is Derived); // true
Debug.log(typeof(boxed));   // Derived
```

`is` still accepts a type name, not a string variable. To check “does this object have this member?” by a runtime string, use `isHasAttr(obj, name)`.

## Implementation

Each Vox class now generates a virtual method:

```cpp
virtual bool vox_reflect_has(const std::string& name) const;
```

It compares the given name against the names of the class's public fields and public methods, and calls the base-class version to include inherited public members. `isHasAttr` performs a virtual call using the object's actual class. Boxed `any` values store the type-erased reflection callback, so `any` preserves this runtime reflection capability. `std::shared_ptr<Base>` is dereferenced first, so a `Derived` object exposes `Derived` members even through a `Base` handle.

The current reflection API provides only member-existence checks (`isHasAttr`) and runtime type checks (`typeof` / `is`). Reading or writing a field by name, invoking a method by name, and enumerating all member names are not available yet.
## Dynamic instantiation and member access through `any`

The reflection metadata is also exposed through `any`:

```vox
any obj = newAny("Box", 7);     // create by class name and public constructor args
Debug.log(obj.read("x"));       // read public field: 7
Debug.log(obj.write("x", 9));   // write public field: true
Debug.log(obj.call("get"));     // call public method: 9
Debug.log(obj.destroy());       // release the object held by any: true
```

| API | Returns | Behavior |
|---|---|---|
| `newAny("ClassName", args...)` | `any` | Looks up the registered ordinary class and calls a public constructor; returns null for an unknown class, no matching constructor, or incompatible argument types. |
| `obj.read("field")` | `any` | Reads a public field. Custom `read` accessors run through the generated getter; private, write-only or missing fields return null. |
| `obj.write("field", value)` | `bool` | Writes a public field. Custom `write` accessors run through the generated setter; `const`, read-only, private or missing fields return false; `value` is converted to the field type, and incompatible value types also return false. |
| `obj.call("method", args...)` | `any` | Calls a public method by name (default parameters are supported) after converting `any` arguments to the parameter types; returns null if the method is missing, has no compatible overload, or args do not match. A successful void call also returns null. |
| `obj.destroy()` | `bool` | Clears the `any` and releases its held object; if this is the last owner, the object's destructor/`_del_` runs. Returns false if it was already null. |

`newAny` registers only concrete, non-generic user classes; interfaces, abstract classes and generic templates cannot be instantiated directly by name. Classes are registered by their simple name (the name returned by `typeof(obj)`); the last registration wins for duplicate class names.

Dynamic `call` currently does not expose methods with `ref` parameters or variadic (`*T`) parameters, because they cannot be safely bound from temporary `any` arguments. Ordinary value parameters, defaults and `void` returns are supported. Dynamic access never bypasses visibility, `const`, or custom `read` / `write` accessors.


## Correct way to call class methods on any

`any` carries runtime reflection metadata, but **ordinary method-call syntax is NOT automatically converted into a dynamic reflection call**. Writing `obj.check(x)` on an `any` variable is checked statically against `any`'s fixed public method table and fails with `NameException: \'any\' has no method named \'check\'`.

Use explicit `.call(...)`: 

```vox
class Check {
    public void check(string text) {
        Debug.log(text);
    }
}

any obj = new Check();
obj.call("check", "day 1");         // correct: runtime reflection of a public method
// obj.check("day 1");               // wrong: direct member syntax does not use reflection
// (Check)obj.check("day 1");        // wrong: dot binds before the cast; still obj.check(...)
```

The other reflection APIs are also explicit: `obj.read("field")`, `obj.write("field", value)`, `obj.typeName()`, `obj.destroy()`. `newAny("Check", args...)` creates a registered public class by name. Dynamic access covers public members only; methods with `ref` parameters or variadic parameters are not supported by dynamic `call` yet.

The old diagnostic hint that suggested “Cast it first” was misleading: casting `any` to a custom class with `(Check)obj` does not currently have correct code generation in this compiler. Use the explicit `.call` form above, or go back to a concrete type/interface.
