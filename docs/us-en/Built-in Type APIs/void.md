# void

`void` means "no return value"; it is not a storable value type.

Use it as a function/method return type, for void-returning callbacks such as `void(int)`, and as `Task<void>` for tasks without a result. You cannot declare a `void` variable, pass a void value, or use `typeof` on one. For an absent value use nullable `T?` or an empty `any`, not `void`.
