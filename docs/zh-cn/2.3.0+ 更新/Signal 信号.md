# Signal 信号（2.3.0）

`signal` 声明一组可被多个函数订阅的事件。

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

输出：

```text
2
1
```

## 订阅语法

```vox
返回类型 函数名(参数...) : 信号名 {
    ...
}
```

也支持带命名空间的信号：

```vox
private void onLanguage(string code) : data.languageChange {
    Debug.log(code);
}
```

## order 顺序

`order` 是命名参数，数值小的处理器先执行，默认 `0`。

```vox
void a(int t) : e(order=10) { ... }
void b(int t) : e(order=-5) { ... }
```

- 只允许写 `order=整数`；
- 不允许位置参数，例如 `: e(2)`；
- 不允许混写，例如 `: e(order=2, order=3)`；
- `order` 必须是整数字面量。

违反时会得到 Vox 语法错误，不会漏成 C++ 错误。

## 规则

- 订阅函数的参数必须与信号参数匹配；
- 同一个函数可以订阅多个信号；
- 处理器按 `order` 升序执行，相同 `order` 保持注册顺序；
- 模块内的订阅会在模块初始化阶段注册；
- 发射信号使用普通调用语法：`e(1);`。
