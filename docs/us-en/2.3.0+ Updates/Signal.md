# Signal (2.3.0)

`signal` declares an event that multiple functions can subscribe to.

```vox
signal e(int t);

void f(int t) : e(order=2) {
    Debug.log(1);
}

void f2(int t) : e(order=1) {
    Debug.log(2);
}

e(1);
```

Output:

```text
2
1
```

## Subscription syntax

```vox
ReturnType functionName(params...) : signalName {
    ...
}
```

Namespaced signals are supported:

```vox
private void onLanguage(string code) : data.languageChange {
    Debug.log(code);
}
```

## order

`order` is a named argument. Lower values run first; the default is `0`.

```vox
void a(int t) : e(order=10) { ... }
void b(int t) : e(order=-5) { ... }
```

Only `order=<integer literal>` is accepted:

- positional arguments such as `: e(2)` are rejected;
- additional arguments are rejected;
- `order` must be an integer literal.

These errors are reported as Vox syntax errors, never as C++ template errors.

## Rules

- Subscriber parameters must match the signal parameters;
- A function may subscribe to multiple signals;
- Handlers run in ascending `order`; equal orders keep registration order;
- Module subscriptions are registered during module initialization;
- Emit with a normal call: `e(1);`.
