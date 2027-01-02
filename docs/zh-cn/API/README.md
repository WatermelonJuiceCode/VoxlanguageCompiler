# Vox 标准库 API 文档

每个库的文档放在同名文件夹里：`<库名>/<库名>.md`。  
每个库的文件夹另有一份 `示例代码.md`，给出该库所有公开方法的完整调用示例，末尾附总结。  
`window` 是多文件库，文件夹里有核心、动画、碰撞、音频、屏幕、海龟和 UI 七篇文档；它的 `示例代码.md` 统一覆盖这七个子模块。

## 核心与基础

| 库 | 说明 |
|---|---|
| [Code](Code/Code.md) | `File`、`Debug`、`range`、路径查询和常用转换 |
| [system](system/system.md) | 环境变量、进程、命令行、系统信息、时间、文件系统和标准 IO |
| [path](path/path.md) | 路径字符串的拼接、规范化、拆分和扩展名 |
| [pathlib](pathlib/pathlib.md) | 面向对象的 `pathlib.Path` 路径工具 |
| [encoding](encoding/encoding.md) | Base64、十六进制和 URL 编解码 |
| [hash](hash/hash.md) | CRC32、MD5 等哈希 |
| [cryptolib](cryptolib/cryptolib.md) | 简单的对称加密封装 |
| [dynamic](dynamic/dynamic.md) | 大整数和大浮点数 |
| [set](set/set.md) | 哈希集合，平均 O(1) 成员查询 |
| [math](math/math.md) | 数学函数、向量和矩阵 |
| [limits](limits/limits.md) | 基础类型存储范围常量 |
| [point](point/point.md) | 底层非拥有指针 `Point<T>`：取地址、读写、算术、下标与空指针 |
| [random](random/random.md) | 可复现的伪随机数 |
| [time](time/time.md) | 时间戳、日期拆分、格式化和休眠 |
| [timer](timer/timer.md) | 开始/停止式秒表 |

## 文本、数据和配置

| 库 | 说明 |
|---|---|
| [json](json/json.md) | JSON 解析与生成 |
| [toml](toml/toml.md) | TOML 配置解析 |
| [yaml](yaml/yaml.md) | YAML 配置解析与生成 |
| [xml](xml/xml.md) | XML 解析与生成 |
| [ini](ini/ini.md) | INI 配置解析与写回 |
| [csv](csv/csv.md) | CSV 表格解析与生成 |
| [re](re/re.md) | 轻量正则表达式 |
| [log](log/log.md) | 分级日志、颜色、文件输出和轮转 |

## 命令行、异步和并发

| 库 | 说明 |
|---|---|
| [argparse](argparse/argparse.md) | 命令行参数、选项和子命令 |
| [asyncio](asyncio/asyncio.md) | 后台任务和 `Task<T>` |
| [thread](thread/thread.md) | 线程、互斥量和原子整数 |
| [edit](edit/edit.md) | 参数校验约束（`Range`、`NonNull` 等） |

## 网络与压缩

| 库 | 说明 |
|---|---|
| [urllib](urllib/urllib.md) | HTTP 请求、URL/查询串编码和 `Response` |
| [ziplib](ziplib/ziplib.md) | ZIP 归档读写 |


## 脚本嵌入

| 库 | 说明 |
|---|---|
| [lua](lua/lua.md) | 嵌入 Lua 5.4，执行脚本、读写全局变量和调用函数 |

## 窗口与图形

| 库 | 说明 |
|---|---|
| [window](window/window.md) | 窗口、绘图、输入、图片、SVG、视频、字体和手柄 |
| [window.animation](window/animation.md) | 逐帧精灵动画（需显式导入 `Code.window.animation`） |
| [window.collision](window/collision.md) | 点、矩形、圆、椭圆、线段、三角形和胶囊体碰撞检测（需显式导入 `Code.window.collision`） |
| [window.audio](window/audio.md) | `Music` / `Sound` 音频播放 |
| [window.screen](window/screen.md) | `Screen` / `ScreenGroup` 场景管理 |
| [window.turtle](window/turtle.md) | 海龟绘图 |
| [window.ui](window/ui.md) | 按钮、输入框、滑条等 UI 组件 |
