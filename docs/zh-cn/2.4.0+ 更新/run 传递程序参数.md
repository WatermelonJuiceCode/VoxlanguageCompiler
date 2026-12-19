# vox run 传递程序参数（2.4.0）

`vox run` 现在像 Python 一样，把源文件之后的程序参数传给 Vox 程序本身：

```powershell
vox run testArgparse.v --hot input.txt output.txt --verbose --count 3 --name "Water Melon"
```

输出：

```text
input   =  input.txt
output  =  output.txt
verbose =  true
count   =  3
name    =  Water Melon
```

## 规则

- 源文件之后、先匹配 Vox 自己的选项（`--hot`、`--debug`、`-O`、`-v` 等）。
- 第一个不是 Vox 选项的参数开始，以及其后的**所有**参数，都原样传给程序。
- 程序参数如果本身以 `-` 开头，使用 `--` 分隔：

```powershell
vox run showargs.v --hot -- --verbose -d "a b"
```

程序收到：

```text
--verbose
-d
a b
```

- `build` 不运行程序，仍然不接受程序参数。
- 普通运行与 `--hot` 使用同一套转发逻辑。
