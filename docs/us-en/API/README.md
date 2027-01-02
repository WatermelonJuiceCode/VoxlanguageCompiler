# Vox Standard Library API

Each library has its own folder and document: `<library>/<library>.md`.  
Every library folder also contains an `Example Code.md` with complete usage examples for all public methods and a closing summary.  
`window` is a multi-file library with seven documents: core, animation, collision, audio, screen, turtle and UI; its `Example Code.md` covers all seven submodules together.

## Core and basics

| Library | Description |
|---|---|
| [Code](Code/Code.md) | `File`, `Debug`, `range`, path queries and common conversions |
| [system](system/system.md) | Environment, processes, CLI, system info, time, filesystem and stdio |
| [path](path/path.md) | Path string join, normalise, split and extension helpers |
| [pathlib](pathlib/pathlib.md) | Object-oriented `pathlib.Path` utilities |
| [encoding](encoding/encoding.md) | Base64, hex and URL encoding/decoding |
| [hash](hash/hash.md) | CRC32, MD5 and related hashes |
| [cryptolib](cryptolib/cryptolib.md) | Small symmetric-encryption wrapper |
| [dynamic](dynamic/dynamic.md) | Arbitrary-size integers and doubles |
| [set](set/set.md) | Hash set with average O(1) membership checks |
| [math](math/math.md) | Math functions, vectors and matrices |
| [limits](limits/limits.md) | Primitive type storage-limit constants |
| [point](point/point.md) | Low-level non-owning `Point<T>`: address-of, read/write, arithmetic, indexing and null checks |
| [random](random/random.md) | Repeatable pseudo-random numbers |
| [time](time/time.md) | Timestamps, date parts, formatting and sleep |
| [timer](timer/timer.md) | Start/stop stopwatch |

## Text, data and configuration

| Library | Description |
|---|---|
| [json](json/json.md) | JSON parsing and generation |
| [toml](toml/toml.md) | TOML configuration parser |
| [yaml](yaml/yaml.md) | YAML parser and emitter |
| [xml](xml/xml.md) | XML parser and emitter |
| [ini](ini/ini.md) | INI parser and writer |
| [csv](csv/csv.md) | CSV table parser and writer |
| [re](re/re.md) | Lightweight regular expressions |
| [log](log/log.md) | Levelled logging, colours, file output and rotation |

## CLI, async and concurrency

| Library | Description |
|---|---|
| [argparse](argparse/argparse.md) | Positional arguments, options and subcommands |
| [asyncio](asyncio/asyncio.md) | Background tasks and `Task<T>` |
| [thread](thread/thread.md) | Threads, mutexes and atomic integers |
| [edit](edit/edit.md) | Argument validators (`Range`, `NonNull`, ...) |

## Network and compression

| Library | Description |
|---|---|
| [urllib](urllib/urllib.md) | HTTP requests, URL/query encoding and `Response` |
| [ziplib](ziplib/ziplib.md) | ZIP archive reading and writing |


## Scripting

| Library | Description |
|---|---|
| [lua](lua/lua.md) | Embed Lua 5.4 to run scripts, access globals and call functions |

## Window and graphics

| Library | Description |
|---|---|
| [window](window/window.md) | Windows, drawing, input, images, SVG, video, fonts and gamepads |
| [window.animation](window/animation.md) | Frame-by-frame sprite animation (requires explicit `Code.window.animation` import) |
| [window.collision](window/collision.md) | Point, rectangle, circle, ellipse, segment, triangle and capsule collision detection (requires explicit `Code.window.collision` import) |
| [window.audio](window/audio.md) | `Music` / `Sound` playback |
| [window.screen](window/screen.md) | `Screen` / `ScreenGroup` scene management |
| [window.turtle](window/turtle.md) | Turtle graphics |
| [window.ui](window/ui.md) | Buttons, inputs, sliders and other UI widgets |
