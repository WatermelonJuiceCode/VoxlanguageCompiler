# Variable Read/Write Accessors

Vox lets a variable declaration carry `read` / `write` accessors. They control whether the variable can be read or written, and custom bodies can define what reading and writing actually do.

Applicable to:

- local variables
- global variables
- class fields (including `static` fields)

Function parameters and `foreach` loop variables do not support this accessor syntax.

## 1. Basic syntax

```vox
string a : read, write; // readable and writable (default)
string b : read;        // read-only
string c : write;       // write-only
string d;               // no accessor list = read, write
```

Only the listed permissions are allowed:

```vox
string ro : read = "init";
Debug.log(ro);      // OK
ro = "changed";     // NameException: variable 'ro' is read-only: cannot assign to it

string wo : write = "init";
wo = "changed";     // OK
Debug.log(wo);      // NameException: variable 'wo' is write-only: cannot read it
```

Permission checks cover plain assignments, compound assignments such as `+=`, `++`/`--`, reads as arguments/return values, etc. Compound assignment and `++`/`--` need both `read` and `write`.

Multiple names in one declaration can have their own accessors:

```vox
string a : read = "a", b : write = "b", c = "c";
```

Class fields are supported too:

```vox
class Box {
    public string text : read{return "Haha";}, write{self.text = value;} = "init";
}
```

## 2. Custom `read`

```vox
string text : read { return "Haha"; }, write { text = value; } = "init";
Debug.log(text); // Haha
```

- A `read { ... }` body must return a value of the declared type;
- Every subsequent read of `text` executes the body and uses its return value instead of the stored value;
- Inside the `read` body, `text` refers directly to raw storage, so it does not recurse into the getter.

Reading a normal variable, class field, or `self.field` all trigger the custom getter.

## 3. Custom `write`

```vox
int raw = 0;
int count : read { return raw; }, write { raw = value; } = 0;

count = 5;      // runs write body: raw = 5
count += 2;     // reads through getter, then runs write body
count++;        // reads old value, writes new value, expression yields old value
Debug.log(count); // 7
```

- A `write { ... }` body has an implicit parameter named `value` of the declared type;
- Assignments pass the assigned value as `value`; `+=`, `++` and friends read the old value through `read`, then write the result through `write`;
- Inside the `write` body, referring to the variable itself by name (or `self.field` for fields) means raw storage, avoiding recursive setters;
- The write body does not return a value;
- Initialization (`= initial value`) writes raw storage directly and does not invoke a custom `write`.

`write { text = value; }` is the usual way to store the incoming value in raw storage. The semicolon may be omitted before the closing brace, as in the user-facing example:

```vox
string text : read{return "Haha";}, write{text = value} = "init";
```

## 4. Class fields

For class fields, the compiler generates getter/setter helper methods. `obj.text`, `self.text`, and unqualified `text` inside the class all go through them.

```vox
class Player {
    public string text : read{return "Haha";}, write{self.text = value;} = "init";

    public void change(string v) {
        self.text = v; // invokes write
    }

    public string current() {
        return self.text; // invokes read
    }
}
```

`public static` fields are supported as well:

```vox
class Flags {
    public static string state : read{return "on";}, write{state = value;} = "on";
}
Debug.log(Flags.state);
Flags.state = "off";
```

## 5. Conflict with Constraint Expressions

A constraint expression (`->`) also restricts writes and conflicts with accessor `write` semantics. A declaration cannot have both:

```vox
using Code.edit;

// Error: both a read/write accessor list and a Range constraint
int count : read, write -> edit.Range[0, 100] = 50;

// OK: constraint only
int count -> edit.Range[0, 100] = 50;
```

Whether the list is `read`, `write`, or `read, write`, adding `->` after it reports a Vox compile-time error at the `->` token:

```text
TypeException: variable 'count' cannot combine read/write accessors with a constraint ('->'): the accessor write conflicts with the constraint expression
```

The same restriction applies to local variables, globals and class fields.

## 6. Diagnostics

Permission and accessor errors point at the specific variable/field token:

```text
NameException: variable 'text' is read-only: cannot assign to it
NameException: variable 'text' is write-only: cannot read it
NameException: field 'text' is read-only: cannot assign to it
```

Unknown accessor names, duplicate accessors, a `read` body without a return value, or an invalid `return` in a `write` body are reported as Vox compile-time exceptions.
