# self、表达式函数体与魔法方法

2.3.0 补齐了 `self` 的使用检查、无花括号方法体以及魔法方法签名的编译期诊断。

## self

`self` 表示当前对象，生成 C++ 时会转成 `(*this)`，不会把 `this` 指针直接暴露给 Vox 代码。

```vox
class Counter {
    private int value = 0;

    public void inc() {
        self.value += 1;
    }

    public int get() const {
        return self.value;
    }
}
```

规则：

- `self` 只能用在实例方法里；静态方法使用会报 Vox TypeException；
- 不能给 `self` 赋值；
- `return self` 要求方法返回类型是当前类或 `self`；
- `self` 可以出现在 `ref` lambda 里，表示捕获当前对象：

```vox
class Counter {
    private int value = 1;

    public int get() {
        int() f = int() => ref {
            return self.value;
        };
        return f();
    }
}
```

错误示例：

```vox
class C {
    public static int f() { return self; }   // static 不能用 self
}

class C {
    public int f() { return self; }          // 返回 int，但 self 是 C
}
```

## 魔法运算不能递归调用自身

在 _add_ / _sub_ / _mul_ / _div_ / _mod_ 里直接写 self + o、self - o 等会再次调用同一个魔法方法，运行时会无限递归直到栈溢出，表现为程序无输出直接退出。

现在会在编译期报：

`	ext
TypeException: Class._add_() uses '_add_' on self and o — this recursively calls itself forever.
` 

应改为构造并返回新对象。

## 表达式函数体

方法或函数可以省略 `{}`，直接写 `return 表达式`：

```vox
class C {
    public int add(int x) return x + 1;
    public string name() const return "C()";
}
```

`const` 修饰符允许写在签名后面，表达式体同样生效。

带花括号的写法不受影响：

```vox
public int add(int x) {
    return x + 1;
}
```

## 魔法方法

所有魔法方法都要求固定签名，不符合会在编译期报 Vox TypeException，而不是漏成 C++ 错误。

| 方法 | 签名 |
|---|---|
| `_init_` | 构造，返回 `void`，不能 `return self` |
| `_new_` | 转换构造，**恰好 1 个参数**，返回 `void` |
| `_del_` | 无参，返回 `void` |
| `_string_` | 无参，返回 `string` |
| `_bool_` | 无参，返回 `bool` |
| `_int_` / `_char_` / `_float_` / `_double_` | 无参，返回对应类型 |
| `_hash_` | 无参，返回 `int64` |
| `_list_` / `_finalList_` | 无参，返回对应容器 |
| `_dict_` / `_finalDict_` | 无参，返回对应容器 |
| `_index_` | 1 个 `int` 参数，返回元素 |
| `_call_` | 任意参数，返回非 void |
| `_neg_` | 无参，返回当前类 |
| `_not_` | 无参，返回非 void |
| `_eq_` / `_ne_` / `_lt_` / `_le_` / `_gt_` / `_ge_` | 1 个当前类参数，返回 `bool` |
| `_add_` / `_sub_` / `_mul_` / `_div_` / `_mod_` | 1 个当前类参数，返回当前类 |
| `_startWith_` / `_endWith_` | 无参，返回 `void` |

### `_init_` 与 `_new_`

```vox
class Distance {
    public int meters = 0;

    public void _new_(int m) {
        self.meters = m;
    }

    public void _init_(int a, int b) {
        self.meters = a + b;
    }
}

Distance a = 10;        // _new_
Distance b = 10, 5;     // _init_(10, 5)
```

- `_new_` 只能有一个参数；
- 同时定义两者时，`_init_` 必须返回 `void`，不能写 `return self`；
- `Class cls = 10, 5;` 会按 `_init_(10, 5)` 构造；
- 只有单参数 `_new_` 却写 `Class cls = 10, 5;`，会报：

```text
ArgumentException: class 'C' has no constructor, but 2 argument(s) were given
```

### lambda 变量调用

函数类型的变量调用会检查参数个数：

```vox
int(int) f = int(int x) => { return x; };
int y = f(1, 2);
```

```text
ArgumentException: function variable 'f' expects 1 argument(s), got 2
```
