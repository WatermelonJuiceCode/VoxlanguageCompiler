/-
## Regex (module)

A small regex engine written in pure Vox: matching, capturing groups, lookahead
and replacement. The syntax follows the usual rules — character classes, quantifiers,
anchors, groups — with the few limits listed below. ✨

What you get:
- Literals, `.`, character classes and ranges (UTF-8 aware)
- Quantifiers `*` `+` `?` `{n}` `{n,}` `{n,m}`, plus lazy variants
- Anchors `^` `$`, word boundaries `\b` `\B`
- Capturing groups, named groups, back references and lookahead
- Alternation `a|b`
- replaceAll / replaceFirst with `$0`, `$1` and `${name}` templates

**中文**

简化版正则表达式引擎

### 示例
```vox
using Code
using Code.re;

re.Regex digits = new re.Regex("\\d+");
if (digits.fullMatch("12345")) { Debug.log("all digits"); }
if (digits.search("abc123"))   { Debug.log("contains digits"); }

FinalList<string> all = digits.findAll("a1b22c333");
// all = ["1", "22", "333"]

string out = re.replaceAll("\\d+", "a1b22c333", "#");
// out = "a#b#c#"
```

# `Code/re.v` 特性总结

## ✅ 已支持

### 匹配模式

| 语法 | 说明 | 示例 |
|---|---|---|
| `abc` | 字面字符 | `abc` 匹配 `"abc"` |
| `.` | 任意字符（UTF-8 感知） | `a.c` 匹配 `"a中c"` |
| `[abc]` | 字符集 | `[aeiou]` |
| `[^abc]` | 否定字符集 | `[^0-9]` |
| `[a-z]` | ASCII 范围 | `[a-zA-Z]` |
| `[\u4e00-\u9fa5]` | Unicode 码点范围 | 常用 CJK 范围 |
| `[中-龥]` | UTF-8 字符范围 | 按码点展开 |

### 量词

| 语法 | 说明 |
|---|---|
| `*` | 0 或多次 |
| `+` | 1 或多次 |
| `?` | 0 或 1 次 |
| `{n}` | 恰好 n 次 |
| `{n,}` | 至少 n 次 |
| `{n,m}` | n 到 m 次 |
| `*?` `+?` `??` `{n,m}?` | 懒惰模式（最小匹配） |

### 锚点与边界

| 语法 | 说明 |
|---|---|
| `^` | 字符串开头 |
| `$` | 字符串结尾 |
| `\b` | 单词边界 |
| `\B` | 非单词边界 |

### 分组与引用

| 语法 | 说明 |
|---|---|
| `(...)` | 捕获分组 |
| `(?<name>...)` | 命名捕获分组 |
| `\1` … `\9` | 反向引用 |
| `(?=...)` | 正向前瞻（零宽） |
| `(?!...)` | 负向前瞻（零宽） |

### 或

| 语法 | 说明 |
|---|---|
| `a\|b` | 或分支，可嵌套 `(a\|b)+\|c` |

### 转义

| 语法 | 说明 |
|---|---|
| `\d` `\D` | 数字 / 非数字 |
| `\w` `\W` | 单词字符 / 非单词字符 |
| `\s` `\S` | 空白 / 非空白 |
| `\.` `\*` `\+` `\?` `\(` `\)` `\[` `\]` `\{` `\}` `\|` `\\` | 特殊字符字面 |
| `\n` `\t` `\r` `\0` | 转义控制字符 |
| `\uXXXX` | Unicode 码点（4 位十六进制） |

### API 方法

| 方法 | 说明 |
|---|---|
| `fullMatch(s)` | 从头到尾完整匹配 |
| `search(s)` | 从任意位置找一处 |
| `find(s)` | 返回第一处匹配起始下标 |
| `findMatches(s)` | 返回所有匹配（含捕获组） |
| `findAll(s)` | 返回所有匹配的字符串 |
| `replaceAll(s, r)` | 替换所有匹配 |
| `replaceFirst(s, r)` | 替换第一处匹配 |

### 替换模板

| 语法 | 说明 |
|---|---|
| `$0` | 整体匹配 |
| `$1` … `$9` | 第 n 个捕获组 |
| `${name}` | 命名捕获组 |

---

## ❌ 不支持

| 特性 | 说明 |
|---|---|
| 后顾 `(?<=...)` `(?<!...)` | 需要反向扫描 |
| 原子组 `(?>...)` | 需要"匹配后不回溯"机制 |
| 非捕获组 `(?:...)` | 当前 `(?:` 会被当作 `(?` 后跟 `:` 处理，可能出错 |
| 命名反向引用 `\k<name>` | 用 `\1` `\2` 代替即可 |
| `\0` 引用整个匹配 | 用 `$0` 在替换里代替 |
| `\p{L}` `\p{Han}` Unicode 属性 | 需要 Unicode 属性表 |
| `\x41` 十六进制转义 | 只有 `\uXXXX` |
| `\u{1F600}` 大括号形式 | 只支持 4 位 |
| `[[:alpha:]]` POSIX 字符类 | 只有 `\d` `\w` `\s` |
| 条件分支 `(?(...)...)` | 极其罕见 |

### 已知行为限制

| 项 | 说明 |
|---|---|
| `\w` `\d` `\s` 只认 ASCII | 中文汉字不算单词字符 |
| `\b` 在中文和 ASCII 之间是边界 | 因为中文不是"单词字符" |
| 大范围字符集展开慢 | `[\u4e00-\u9fa5]` 展开 2 万码点，O(n²) 拼接 |
| 自引用组 `(a\1)` 匹配失败 | 与 JS/Python 行为一致 |
| 回溯可能爆炸 | `(a+)+b` 这种指数级回溯慢 |
-/

// ===================== Token 类型常量 =====================
const int RTOK_CHAR           = 1;
const int RTOK_ANY            = 2;
const int RTOK_CLASS          = 3;
const int RTOK_ANCHOR_S       = 4;
const int RTOK_ANCHOR_E       = 5;
const int RTOK_GROUP          = 6;
const int RTOK_WORDB          = 7;
const int RTOK_ALT            = 8;
const int RTOK_SEQ            = 9;
const int RTOK_LOOKAHEAD_POS  = 10;   // (?=...)
const int RTOK_LOOKAHEAD_NEG  = 11;   // (?!...)
const int RTOK_BACKREF        = 12;   // \1 \2 ...
const int RTOK_NONCAP         = 13;   // (?:...)

// ===================== 编译后的 Token =====================
/-
One compiled piece of a regular expression.
正则表达式编译之后的一个片段。
-/
class RToken {
    public int type;
    public char ch;
    public string chars;
    public bool negate;
    public int minRep;
    public int maxRep;
    public int groupIdx;              // GROUP: 组号；BACKREF: 引用的组号
    public List<RToken> children;
    public bool lazy;

    /-
    Starts as a plain single-character token.
    初始化为一个普通的单字符 token。
    -/
    public void _init_() {
        self.type     = RTOK_CHAR;
        self.ch       = ' ';
        self.chars    = "";
        self.negate   = false;
        self.minRep   = 1;
        self.maxRep   = 1;
        self.groupIdx = 0;
        self.children = {};
        self.lazy     = false;
    }
}

// ===================== 匹配结果 =====================
/-
One match: where it starts, where it ends, and the captured groups.
一次匹配：起点、终点，以及捕获到的那些分组。
-/
class Match {
    public int start;
    public int end;
    public FinalList<string> groups;
    public Dict<string, string> named;

    /-
    An empty match sitting at position 0.
    位置 0 处的空匹配。
    -/
    public void _init_() {
        self.start  = 0;
        self.end    = 0;
        self.groups = {};
        self.named  = {};
    }
}

// ===================== 正则表达式类 =====================
/-
A compiled regular expression; compile once, match many times. 😊
编译好的正则表达式，编译一次就能反复匹配。
-/
class Regex {
    public string pattern;
    public List<RToken> tokens;
    public int groupCount;

    private List<int> _gStart;
    private List<int> _gEnd;
    private Dict<string, int> _namedGroups;
    private List<string> _groupNames;

    /-
    Compiles the pattern right away.
    传入模式并立刻编译。
    参数：
     - pattern (string)：正则模式
    -/
    public void _init_(string pattern) {
        self.pattern      = pattern;
        self.groupCount   = 0;
        self.tokens       = {};
        self._gStart      = {};
        self._gEnd        = {};
        self._namedGroups = {};
        self._groupNames  = {};
        self.compile();
        self._resetGroups();
    }

    // ===================== 编译 =====================
    private void compile() {
        int i = 0;
        int gc = 0;
        self.tokens = self._compileList(0, ref i, ref gc);
        self.groupCount = gc;
    }

    private List<RToken> _compileList(int startIdx, ref int endIdx, ref int groupCounter) {
        List<List<RToken>> branches = {};
        List<RToken> curBranch = {};
        int i = startIdx;
        int n = self.pattern.byteSize();

        while (i < n) {
            char c = (char)self.pattern.byteAt(i);

            if (c == ')') {
                branches.add(curBranch);
                endIdx = i + 1;
                return self._buildAltIfNeeded(branches);
            }

            if (c == '|') {
                branches.add(curBranch);
                curBranch = {};
                i = i + 1;
                continue;
            }

            RToken tok = new RToken();

            if (c == '(') {
                i = i + 1;
                string groupName = "";
                bool isNamed = false;
                int specialType = 0;   // 0=普通, 1=(?=), 2=(?!)

                if (i < n && (char)self.pattern.byteAt(i) == '?') {
                    i = i + 1;
                    if (i < n && (char)self.pattern.byteAt(i) == '<') {
                        if (i + 1 < n && ((char)self.pattern.byteAt(i + 1) == '=' ||
                                           (char)self.pattern.byteAt(i + 1) == '!')) {
                            raise ValueException("re: lookbehind is not supported");
                        }
                        i = i + 1;
                        while (i < n && (char)self.pattern.byteAt(i) != '>') {
                            groupName = groupName + string((char)self.pattern.byteAt(i));
                            i = i + 1;
                        }
                        if (i < n) { i = i + 1; }
                        isNamed = true;
                    } else if (i < n && (char)self.pattern.byteAt(i) == '=') {
                        i = i + 1;
                        specialType = 1;
                    } else if (i < n && (char)self.pattern.byteAt(i) == '!') {
                        i = i + 1;
                        specialType = 2;
                    } else if (i < n && (char)self.pattern.byteAt(i) == ':') {
                        i = i + 1;
                        specialType = 3;
                    } else if (i < n && (char)self.pattern.byteAt(i) == '>') {
                        raise ValueException("re: atomic groups are not supported");
                    } else if (i < n && (char)self.pattern.byteAt(i) == '(') {
                        raise ValueException("re: conditional groups are not supported");
                    }
                }

                if (specialType == 0) {
                    groupCounter = groupCounter + 1;
                    int myGroup = groupCounter;
                    self._groupNames.add(groupName);
                    if (isNamed && groupName != "") {
                        self._namedGroups.add(groupName, myGroup);
                    }
                    int innerEnd = 0;
                    List<RToken> inner = self._compileList(i, ref innerEnd, ref groupCounter);
                    i = innerEnd;
                    tok.type     = RTOK_GROUP;
                    tok.groupIdx = myGroup;
                    tok.children = inner;
                } else {
                    int innerEnd = 0;
                    List<RToken> inner = self._compileList(i, ref innerEnd, ref groupCounter);
                    i = innerEnd;
                    if (specialType == 1) {
                        tok.type = RTOK_LOOKAHEAD_POS;
                    } else if (specialType == 2) {
                        tok.type = RTOK_LOOKAHEAD_NEG;
                    } else {
                        tok.type = RTOK_NONCAP;
                    }
                    tok.children = inner;
                }
            } else if (c == '^') {
                tok.type = RTOK_ANCHOR_S;
                i = i + 1;
            } else if (c == '$') {
                tok.type = RTOK_ANCHOR_E;
                i = i + 1;
            } else if (c == '.') {
                tok.type = RTOK_ANY;
                i = i + 1;
            } else if (c == '[') {
                i = i + 1;
                tok.type = RTOK_CLASS;
                if (i < n && (char)self.pattern.byteAt(i) == '^') {
                    tok.negate = true;
                    i = i + 1;
                }
                string set = "";
                while (i < n && (char)self.pattern.byteAt(i) != ']') {
                    int cpLo = -1;
                    string bytesLo = "";
                    if ((char)self.pattern.byteAt(i) == '\\' && i + 1 < n) {
                        char esc = (char)self.pattern.byteAt(i + 1);
                        if (esc == 'u' && i + 2 < n && (char)self.pattern.byteAt(i + 2) == '{') {
                            int j = i + 3;
                            int cp = 0;
                            int digits = 0;
                            bool bad = false;
                            while (j < n && (char)self.pattern.byteAt(j) != '}') {
                                int dv = self._hexVal((char)self.pattern.byteAt(j));
                                if (dv < 0) { bad = true; break; }
                                cp = cp * 16 + dv;
                                digits = digits + 1;
                                j = j + 1;
                            }
                            if (bad || j >= n || digits == 0 || digits > 6 || cp > 1114111) {
                                raise ValueException("re: invalid \u{...} escape in character class");
                            }
                            cpLo = cp;
                            bytesLo = self._cpToUtf8(cpLo);
                            i = j + 1;
                        } else if (esc == 'u' && i + 5 < n) {
                            cpLo = self._hex4(self.pattern, i + 2);
                            bytesLo = self._cpToUtf8(cpLo);
                            i = i + 6;
                        } else if (esc == 'x' && i + 3 < n) {
                            int hi = self._hexVal((char)self.pattern.byteAt(i + 2));
                            int lo = self._hexVal((char)self.pattern.byteAt(i + 3));
                            if (hi < 0 || lo < 0) { raise ValueException("re: invalid \x escape in character class"); }
                            cpLo = hi * 16 + lo;
                            bytesLo = self._cpToUtf8(cpLo);
                            i = i + 4;
                        } else if (esc == 'd' || esc == 'D' || esc == 'w' || esc == 'W'
                                   || esc == 's' || esc == 'S') {
                            set = set + self._classOf(esc);
                            i = i + 2;
                            continue;
                        } else if (esc == 'n') { bytesLo = "\n"; i = i + 2; }
                        else if (esc == 't')   { bytesLo = "\t"; i = i + 2; }
                        else if (esc == 'r')   { bytesLo = "\r"; i = i + 2; }
                        else if (esc == '0')   { bytesLo = "\0"; i = i + 2; }
                        else                   { bytesLo = string(esc); i = i + 2; }
                        if (cpLo < 0) {
                            cpLo = self._utf8Decode(bytesLo, 0);
                        }
                    } else {
                        int charLen = self._utf8CharLen((char)self.pattern.byteAt(i));
                        int k = 0;
                        while (k < charLen && i + k < n) {
                            bytesLo = bytesLo + string((char)self.pattern.byteAt(i + k));
                            k = k + 1;
                        }
                        i = i + charLen;
                        cpLo = self._utf8Decode(bytesLo, 0);
                    }

                    if (i + 1 < n
                        && (char)self.pattern.byteAt(i) == '-'
                        && (char)self.pattern.byteAt(i + 1) != ']') {
                        int j = i + 1;
                        int cpHi = -1;
                        bool rangeInvalid = false;
                        if ((char)self.pattern.byteAt(j) == '\\' && j + 1 < n) {
                            char esc = (char)self.pattern.byteAt(j + 1);
                            if (esc == 'u' && j + 5 < n) {
                                cpHi = self._hex4(self.pattern, j + 2);
                                j = j + 6;
                            } else if (esc == 'd' || esc == 'D' || esc == 'w' || esc == 'W'
                                       || esc == 's' || esc == 'S') {
                                rangeInvalid = true;
                            } else {
                                int charLen = self._utf8CharLen((char)self.pattern.byteAt(j + 1));
                                string bytesHi = "";
                                int k = 0;
                                while (k < charLen && j + 1 + k < n) {
                                    bytesHi = bytesHi + string((char)self.pattern.byteAt(j + 1 + k));
                                    k = k + 1;
                                }
                                cpHi = self._utf8Decode(bytesHi, 0);
                                j = j + 1 + charLen;
                            }
                        } else {
                            int charLen = self._utf8CharLen((char)self.pattern.byteAt(j));
                            string bytesHi = "";
                            int k = 0;
                            while (k < charLen && j + k < n) {
                                bytesHi = bytesHi + string((char)self.pattern.byteAt(j + k));
                                k = k + 1;
                            }
                            cpHi = self._utf8Decode(bytesHi, 0);
                            j = j + charLen;
                        }

                        if (!rangeInvalid && cpHi >= cpLo) {
                            int cp = cpLo;
                            while (cp <= cpHi) {
                                set = set + self._cpToUtf8(cp);
                                cp = cp + 1;
                            }
                            i = j;
                        } else {
                            set = set + bytesLo;
                            set = set + "-";
                            i = i + 1;
                        }
                    } else {
                        set = set + bytesLo;
                    }
                }
                if (i < n) { i = i + 1; }
                tok.chars = set;
            } else if (c == '\\') {
                i = i + 1;
                if (i >= n) {
                    tok.type  = RTOK_CHAR;
                    tok.ch    = '\\';
                    tok.chars = "\\";
                } else {
                    char esc = (char)self.pattern.byteAt(i);
                    if (esc == 'd' || esc == 'D' || esc == 'w' || esc == 'W'
                        || esc == 's' || esc == 'S') {
                        tok.type   = RTOK_CLASS;
                        tok.negate = (esc == 'D' || esc == 'W' || esc == 'S');
                        tok.chars  = self._classOf(esc);
                        i = i + 1;
                    } else if (esc == 'b' || esc == 'B') {
                        tok.type   = RTOK_WORDB;
                        tok.negate = (esc == 'B');
                        i = i + 1;
                    } else if (esc >= '1' && esc <= '9') {
                        // 反向引用
                        tok.type     = RTOK_BACKREF;
                        tok.groupIdx = int(esc) - int('0');
                        i = i + 1;
                    } else if (esc == 'k' && i + 1 < n && (char)self.pattern.byteAt(i + 1) == '<') {
                        int j = i + 2;
                        string refName = "";
                        while (j < n && (char)self.pattern.byteAt(j) != '>') {
                            refName = refName + string((char)self.pattern.byteAt(j));
                            j = j + 1;
                        }
                        if (j >= n || refName.size() == 0 || !self._namedGroups.contains(refName)) {
                            raise ValueException("re: unknown named backreference '" + refName + "'");
                        }
                        tok.type = RTOK_BACKREF;
                        tok.groupIdx = self._namedGroups[refName];
                        i = j + 1;
                    } else if (esc == 'x' && i + 2 < n) {
                        int hi = self._hexVal((char)self.pattern.byteAt(i + 1));
                        int lo = self._hexVal((char)self.pattern.byteAt(i + 2));
                        if (hi < 0 || lo < 0) { raise ValueException("re: invalid \x escape"); }
                        string bytes = self._cpToUtf8(hi * 16 + lo);
                        tok.type = RTOK_CHAR;
                        tok.ch = bytes[0];
                        tok.chars = bytes;
                        i = i + 3;
                    } else if (esc == 'u' && i + 1 < n && (char)self.pattern.byteAt(i + 1) == '{') {
                        int j = i + 2;
                        int cp = 0;
                        int digits = 0;
                        bool bad = false;
                        while (j < n && (char)self.pattern.byteAt(j) != '}') {
                            int dv = self._hexVal((char)self.pattern.byteAt(j));
                            if (dv < 0) { bad = true; break; }
                            cp = cp * 16 + dv;
                            digits = digits + 1;
                            j = j + 1;
                        }
                        if (bad || j >= n || digits == 0 || digits > 6 || cp > 1114111) {
                            raise ValueException("re: invalid \u{...} escape");
                        }
                        string bytes = self._cpToUtf8(cp);
                        tok.type = RTOK_CHAR;
                        tok.ch = bytes[0];
                        tok.chars = bytes;
                        i = j + 1;
                    } else if (esc == 'u' && i + 4 < n) {
                        // \uXXXX —— 字符类外部也支持 Unicode 转义
                        int cp = self._hex4(self.pattern, i + 1);
                        string bytes = self._cpToUtf8(cp);
                        tok.type  = RTOK_CHAR;
                        tok.ch    = bytes[0];
                        tok.chars = bytes;
                        i = i + 5;      // 跳过 'u' + 4 位十六进制
                    } else {
                        tok.type  = RTOK_CHAR;
                        char ec   = self._escapeChar(esc);
                        tok.ch    = ec;
                        tok.chars = string(ec);
                        i = i + 1;
                    }
                }
            } else {
                int charLen = self._utf8CharLen(c);
                string chBytes = "";
                int k = 0;
                while (k < charLen && i + k < n) {
                    chBytes = chBytes + string((char)self.pattern.byteAt(i + k));
                    k = k + 1;
                }
                i = i + charLen;
                tok.type  = RTOK_CHAR;
                tok.ch    = c;
                tok.chars = chBytes;
            }

            // ---- 重复修饰符 ----
            if (i < n) {
                char rep = (char)self.pattern.byteAt(i);
                if (rep == '*') {
                    tok.minRep = 0;
                    tok.maxRep = -1;
                    i = i + 1;
                    if (i < n && (char)self.pattern.byteAt(i) == '?') { tok.lazy = true; i = i + 1; }
                } else if (rep == '+') {
                    tok.minRep = 1;
                    tok.maxRep = -1;
                    i = i + 1;
                    if (i < n && (char)self.pattern.byteAt(i) == '?') { tok.lazy = true; i = i + 1; }
                } else if (rep == '?') {
                    tok.minRep = 0;
                    tok.maxRep = 1;
                    i = i + 1;
                    if (i < n && (char)self.pattern.byteAt(i) == '?') { tok.lazy = true; i = i + 1; }
                } else if (rep == '{') {
                    int save = i;
                    i = i + 1;
                    int v1 = 0;
                    bool hasDigit1 = false;
                    while (i < n && (char)self.pattern.byteAt(i) >= '0' && (char)self.pattern.byteAt(i) <= '9') {
                        v1 = v1 * 10 + (int((char)self.pattern.byteAt(i)) - int('0'));
                        i = i + 1;
                        hasDigit1 = true;
                    }
                    if (!hasDigit1) {
                        i = save;
                    } else {
                        bool ok = false;
                        if (i < n && (char)self.pattern.byteAt(i) == ',') {
                            i = i + 1;
                            if (i < n && (char)self.pattern.byteAt(i) == '}') {
                                i = i + 1;
                                tok.minRep = v1;
                                tok.maxRep = -1;
                                ok = true;
                            } else {
                                int v2 = 0;
                                bool hasDigit2 = false;
                                while (i < n && (char)self.pattern.byteAt(i) >= '0' && (char)self.pattern.byteAt(i) <= '9') {
                                    v2 = v2 * 10 + (int((char)self.pattern.byteAt(i)) - int('0'));
                                    i = i + 1;
                                    hasDigit2 = true;
                                }
                                if (hasDigit2 && i < n && (char)self.pattern.byteAt(i) == '}') {
                                    i = i + 1;
                                    tok.minRep = v1;
                                    tok.maxRep = v2;
                                    ok = true;
                                }
                            }
                        } else if (i < n && (char)self.pattern.byteAt(i) == '}') {
                            i = i + 1;
                            tok.minRep = v1;
                            tok.maxRep = v1;
                            ok = true;
                        }
                        if (ok) {
                            if (i < n && (char)self.pattern.byteAt(i) == '?') {
                                tok.lazy = true;
                                i = i + 1;
                            }
                        } else {
                            i = save;
                        }
                    }
                }
            }

            curBranch.add(tok);
        }

        branches.add(curBranch);
        endIdx = i;
        return self._buildAltIfNeeded(branches);
    }

    private List<RToken> _buildAltIfNeeded(List<List<RToken>> branches) {
        if (branches.size() == 1) {
            return branches[0];
        }
        RToken alt = new RToken();
        alt.type     = RTOK_ALT;
        alt.children = {};
        int k = 0;
        while (k < branches.size()) {
            RToken seq = new RToken();
            seq.type     = RTOK_SEQ;
            seq.children = branches[k];
            alt.children.add(seq);
            k = k + 1;
        }
        List<RToken> result = {};
        result.add(alt);
        return result;
    }

    private string _expandEscape(char esc) {
        if (esc == 'd') { return "0123456789"; }
        if (esc == 'w') {
            return "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_";
        }
        if (esc == 's') { return " \t\n\r"; }
        if (esc == 'n') { return "\n"; }
        if (esc == 't') { return "\t"; }
        if (esc == 'r') { return "\r"; }
        if (esc == 'b') { return "\b"; }
        return string(esc);
    }

    private string _classOf(char esc) {
        if (esc == 'd' || esc == 'D') { return "0123456789"; }
        if (esc == 'w' || esc == 'W') {
            return "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_";
        }
        if (esc == 's' || esc == 'S') { return " \t\n\r"; }
        return "";
    }

    private char _escapeChar(char esc) {
        if (esc == 'n') { return '\n'; }
        if (esc == 't') { return '\t'; }
        if (esc == 'r') { return '\r'; }
        if (esc == '0') { return '\0'; }
        return esc;
    }

    private bool _isWordChar(char c) {
        if (c >= 'a' && c <= 'z') { return true; }
        if (c >= 'A' && c <= 'Z') { return true; }
        if (c >= '0' && c <= '9') { return true; }
        if (c == '_') { return true; }
        return false;
    }

    // ===================== UTF-8 =====================
    private int _utf8CharLen(char b) {
        int byt = int(b) & 0xFF;
        if ((byt & 0x80) == 0)    { return 1; }
        if ((byt & 0xE0) == 0xC0) { return 2; }
        if ((byt & 0xF0) == 0xE0) { return 3; }
        if ((byt & 0xF8) == 0xF0) { return 4; }
        return 1;
    }

    private int _hexVal(char h) {
        if (h >= '0' && h <= '9') { return int(h) - int('0'); }
        if (h >= 'a' && h <= 'f') { return int(h) - int('a') + 10; }
        if (h >= 'A' && h <= 'F') { return int(h) - int('A') + 10; }
        return -1;
    }

    private int _hex4(string s, int off) {
        int v = 0;
        int k = 0;
        while (k < 4 && off + k < s.byteSize()) {
            char h = (char)s.byteAt(off + k);
            int d = -1;
            if (h >= '0' && h <= '9')      { d = int(h) - int('0'); }
            else if (h >= 'a' && h <= 'f') { d = int(h) - int('a') + 10; }
            else if (h >= 'A' && h <= 'F') { d = int(h) - int('A') + 10; }
            if (d < 0) { break; }
            v = v * 16 + d;
            k = k + 1;
        }
        return v;
    }

    private string _cpToUtf8(int cp) {
        string r = "";
        if (cp < 0x80) {
            r = r + string(char(cp & 0x7F));
        } else if (cp < 0x800) {
            r = r + string(char(0xC0 | ((cp >> 6) & 0x1F)));
            r = r + string(char(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            r = r + string(char(0xE0 | ((cp >> 12) & 0x0F)));
            r = r + string(char(0x80 | ((cp >> 6) & 0x3F)));
            r = r + string(char(0x80 | (cp & 0x3F)));
        } else {
            r = r + string(char(0xF0 | ((cp >> 18) & 0x07)));
            r = r + string(char(0x80 | ((cp >> 12) & 0x3F)));
            r = r + string(char(0x80 | ((cp >> 6) & 0x3F)));
            r = r + string(char(0x80 | (cp & 0x3F)));
        }
        return r;
    }

    private int _utf8Decode(string s, int off) {
        if (off >= s.byteSize()) { return -1; }
        int b0 = int((char)s.byteAt(off)) & 0xFF;
        if ((b0 & 0x80) == 0) { return b0; }
        if ((b0 & 0xE0) == 0xC0) {
            if (off + 1 >= s.byteSize()) { return b0; }
            int b1 = int((char)s.byteAt(off + 1)) & 0x3F;
            return ((b0 & 0x1F) << 6) | b1;
        }
        if ((b0 & 0xF0) == 0xE0) {
            if (off + 2 >= s.byteSize()) { return b0; }
            int b1 = int((char)s.byteAt(off + 1)) & 0x3F;
            int b2 = int((char)s.byteAt(off + 2)) & 0x3F;
            return ((b0 & 0x0F) << 12) | (b1 << 6) | b2;
        }
        if ((b0 & 0xF8) == 0xF0) {
            if (off + 3 >= s.byteSize()) { return b0; }
            int b1 = int((char)s.byteAt(off + 1)) & 0x3F;
            int b2 = int((char)s.byteAt(off + 2)) & 0x3F;
            int b3 = int((char)s.byteAt(off + 3)) & 0x3F;
            return ((b0 & 0x07) << 18) | (b1 << 12) | (b2 << 6) | b3;
        }
        return b0;
    }

    // ===================== 组状态 =====================
    private void _resetGroups() {
        self._gStart = {};
        self._gEnd   = {};
        int k = 0;
        while (k <= self.groupCount) {
            self._gStart.add(-1);
            self._gEnd.add(-1);
            k = k + 1;
        }
    }

    // 全组快照
    private void _snapGroups(List<int>& outStart, List<int>& outEnd) {
        outStart = {};
        outEnd   = {};
        int g = 0;
        while (g < self._gStart.size()) {
            outStart.add(self._gStart[g]);
            outEnd.add(self._gEnd[g]);
            g = g + 1;
        }
    }

    // 全组恢复
    private void _restoreGroups(List<int>& snapStart, List<int>& snapEnd) {
        int g = 0;
        while (g < self._gStart.size()) {
            self._gStart[g] = snapStart[g];
            self._gEnd[g]   = snapEnd[g];
            g = g + 1;
        }
    }

    // ===================== 匹配 =====================
    private bool _matchTokens(List<RToken> tokenList, int tokenIdx,
                              string s, int sIdx, ref int endIdx,
                              int minEndIdx = -1) {
        if (tokenIdx >= tokenList.size()) {
            // 必须到达最小结束位置才算成功
            if (minEndIdx >= 0 && sIdx < minEndIdx) {
                return false;
            }
            endIdx = sIdx;
            return true;
        }

        RToken tok = tokenList[tokenIdx];

        // ---- 或分支 ----
        if (tok.type == RTOK_ALT) {
            int k = 0;
            while (k < tok.children.size()) {
                List<int> snapStart = {};
                List<int> snapEnd   = {};
                self._snapGroups(ref snapStart, ref snapEnd);
                RToken seq = tok.children[k];
                int innerEnd = 0;
                if (self._matchTokens(seq.children, 0, s, sIdx, ref innerEnd, minEndIdx)) {
                    int nextEnd = 0;
                    if (self._matchTokens(tokenList, tokenIdx + 1, s, innerEnd, ref nextEnd, minEndIdx)) {
                        endIdx = nextEnd;
                        return true;
                    }
                }
                self._restoreGroups(ref snapStart, ref snapEnd);
                k = k + 1;
            }
            return false;
        }

        // ---- 普通组（非重复）特殊处理，支持"多吃一点" ----
        if (tok.type == RTOK_GROUP && tok.minRep == 1 && tok.maxRep == 1) {
            int gi = tok.groupIdx;
            int lastEnd = sIdx - 1;
            while (true) {
                List<int> snapStart = {};
                List<int> snapEnd   = {};
                self._snapGroups(ref snapStart, ref snapEnd);

                self._gStart[gi] = sIdx;
                int nextMin = lastEnd + 1;
                int innerEnd = 0;
                if (!self._matchTokens(tok.children, 0, s, sIdx, ref innerEnd, nextMin)) {
                    break;      // 子节点已无法消耗更多，停止
                }
                self._gEnd[gi] = innerEnd;

                int nextEnd = 0;
                if (self._matchTokens(tokenList, tokenIdx + 1, s, innerEnd, ref nextEnd, minEndIdx)) {
                    endIdx = nextEnd;
                    return true;
                }

                self._restoreGroups(ref snapStart, ref snapEnd);
                lastEnd = innerEnd;    // 下一轮强制组多消耗至少 1 个字符
            }
            return false;
        }

        // ---- 普通 token 重复 ----
        int maxCount = tok.maxRep;
        if (maxCount < 0) {
            maxCount = s.byteSize() - sIdx + 1;
        }

        if (tok.lazy) {
            int count = tok.minRep;
            while (count <= maxCount) {
                List<int> snapStart = {};
                List<int> snapEnd   = {};
                self._snapGroups(ref snapStart, ref snapEnd);
                int curSIdx = sIdx;
                bool ok = true;
                int k = 0;
                while (k < count) {
                    int consumed = 0;
                    if (!self._singleMatch(tok, s, curSIdx, ref consumed)) { ok = false; break; }
                    if (consumed == 0 && k < count - 1) { ok = false; break; }
                    curSIdx = curSIdx + consumed;
                    k = k + 1;
                }
                if (ok) {
                    int nextEnd = 0;
                    if (self._matchTokens(tokenList, tokenIdx + 1, s, curSIdx, ref nextEnd, minEndIdx)) {
                        endIdx = nextEnd;
                        return true;
                    }
                }
                self._restoreGroups(ref snapStart, ref snapEnd);
                count = count + 1;
            }
        } else {
            int count = maxCount;
            while (count >= tok.minRep) {
                List<int> snapStart = {};
                List<int> snapEnd   = {};
                self._snapGroups(ref snapStart, ref snapEnd);
                int curSIdx = sIdx;
                bool ok = true;
                int k = 0;
                while (k < count) {
                    int consumed = 0;
                    if (!self._singleMatch(tok, s, curSIdx, ref consumed)) { ok = false; break; }
                    if (consumed == 0 && k < count - 1) { ok = false; break; }
                    curSIdx = curSIdx + consumed;
                    k = k + 1;
                }
                if (ok) {
                    int nextEnd = 0;
                    if (self._matchTokens(tokenList, tokenIdx + 1, s, curSIdx, ref nextEnd, minEndIdx)) {
                        endIdx = nextEnd;
                        return true;
                    }
                }
                self._restoreGroups(ref snapStart, ref snapEnd);
                count = count - 1;
            }
        }
        return false;
    }

    // 单个 token 匹配一次
    private bool _singleMatch(RToken tok, string s, int sIdx, ref int consumed) {
        consumed = 0;

        if (tok.type == RTOK_ANCHOR_S) {
            if (sIdx == 0) { return true; }
            return false;
        }
        if (tok.type == RTOK_ANCHOR_E) {
            if (sIdx == s.byteSize()) { return true; }
            return false;
        }

        if (tok.type == RTOK_WORDB) {
            bool leftWord  = false;
            bool rightWord = false;
            if (sIdx > 0) {
                leftWord = self._isWordChar((char)s.byteAt(sIdx - 1));
            }
            if (sIdx < s.byteSize()) {
                rightWord = self._isWordChar((char)s.byteAt(sIdx));
            }
            bool isBoundary = (leftWord != rightWord);
            if (tok.negate) {
                isBoundary = !isBoundary;
            }
            if (isBoundary) {
                consumed = 0;
                return true;
            }
            return false;
        }

        // ---- 前瞻 (?=...) / (?!...) ----
        if (tok.type == RTOK_LOOKAHEAD_POS || tok.type == RTOK_LOOKAHEAD_NEG) {
            List<int> snapStart = {};
            List<int> snapEnd   = {};
            self._snapGroups(ref snapStart, ref snapEnd);

            int innerEnd = 0;
            bool matched = self._matchTokens(tok.children, 0, s, sIdx, ref innerEnd);

            if (tok.type == RTOK_LOOKAHEAD_POS) {
                if (matched) {
                    consumed = 0;
                    return true;
                }
                self._restoreGroups(ref snapStart, ref snapEnd);
                return false;
            } else {
                // 负向：匹配成功则失败；匹配失败则成功
                if (matched) {
                    self._restoreGroups(ref snapStart, ref snapEnd);
                    return false;
                }
                self._restoreGroups(ref snapStart, ref snapEnd);
                consumed = 0;
                return true;
            }
        }

        // ---- 反向引用 \1 \2 ... ----
        if (tok.type == RTOK_BACKREF) {
            int gi = tok.groupIdx;
            if (gi < 0 || gi >= self._gStart.size()) { return false; }
            int gs = self._gStart[gi];
            int ge = self._gEnd[gi];
            if (gs < 0 || ge < 0 || ge < gs) { return false; }
            int refLen = ge - gs;
            if (sIdx + refLen > s.byteSize()) { return false; }
            int k = 0;
            while (k < refLen) {
                if ((char)s.byteAt(gs + k) != (char)s.byteAt(sIdx + k)) { return false; }
                k = k + 1;
            }
            consumed = refLen;
            return true;
        }

        // ---- 非捕获分组 ----
        if (tok.type == RTOK_NONCAP) {
            int innerEnd = 0;
            if (self._matchTokens(tok.children, 0, s, sIdx, ref innerEnd)) {
                consumed = innerEnd - sIdx;
                return true;
            }
            return false;
        }

        // ---- 分组 ----
        if (tok.type == RTOK_GROUP) {
            int gi = tok.groupIdx;
            List<int> snapStart = {};
            List<int> snapEnd   = {};
            self._snapGroups(ref snapStart, ref snapEnd);

            self._gStart[gi] = sIdx;

            int innerEnd = 0;
            if (self._matchTokens(tok.children, 0, s, sIdx, ref innerEnd)) {
                self._gEnd[gi] = innerEnd;
                consumed = innerEnd - sIdx;
                return true;
            }

            self._restoreGroups(ref snapStart, ref snapEnd);
            return false;
        }

        if (tok.type == RTOK_SEQ) {
            return false;
        }

        if (sIdx >= s.byteSize()) {
            return false;
        }

        char c = (char)s.byteAt(sIdx);

        if (tok.type == RTOK_ANY) {
            // 默认不匹配换行（与大多数正则引擎一致）
            if (c == '\n') { return false; }
            consumed = self._utf8CharLen(c);
            return true;
        }

        if (tok.type == RTOK_CHAR) {
            int len = tok.chars.byteSize();
            if (len == 0) {
                if (c == tok.ch) { consumed = 1; return true; }
                return false;
            }
            if (sIdx + len > s.byteSize()) { return false; }
            int k = 0;
            while (k < len) {
                if ((char)tok.chars.byteAt(k) != (char)s.byteAt(sIdx + k)) { return false; }
                k = k + 1;
            }
            consumed = len;
            return true;
        }

        if (tok.type == RTOK_CLASS) {
            int charLen = self._utf8CharLen(c);
            bool inSet = false;
            int i = 0;
            while (i < tok.chars.byteSize()) {
                int setCharLen = self._utf8CharLen((char)tok.chars.byteAt(i));
                if (i + setCharLen <= tok.chars.byteSize()
                    && sIdx + setCharLen <= s.byteSize()) {
                    bool match = true;
                    int k = 0;
                    while (k < setCharLen) {
                        if ((char)tok.chars.byteAt(i + k) != (char)s.byteAt(sIdx + k)) { match = false; break; }
                        k = k + 1;
                    }
                    if (match) { inSet = true; break; }
                }
                i = i + setCharLen;
            }
            if (tok.negate) { inSet = !inSet; }
            if (inSet) {
                consumed = charLen;
                return true;
            }
            return false;
        }

        return false;
    }

    // ===================== 公共 API =====================

    /-
    True when the whole string matches the pattern.
    整个字符串完全匹配时返回 true。
    参数：
     - s (string)：要检查的文本
    返回：
     - bool：是否从头到尾都匹配
    -/
    public bool fullMatch(string s) {
        self._resetGroups();
        self._gStart[0] = 0;
        int end = 0;
        if (!self._matchTokens(self.tokens, 0, s, 0, ref end)) { return false; }
        if (end != s.byteSize()) { return false; }
        self._gEnd[0] = end;
        return true;
    }

    /-
    True when the pattern matches anywhere in the string.
    字符串里任意位置能匹配就返回 true。
    参数：
     - s (string)：要搜索的文本
    返回：
     - bool：是否找到匹配
    -/
    public bool search(string s) {
        int start = 0;
        while (start <= s.byteSize()) {
            self._resetGroups();
            self._gStart[0] = start;
            int end = 0;
            if (self._matchTokens(self.tokens, 0, s, start, ref end)) {
                self._gEnd[0] = end;
                return true;
            }
            start = start + 1;
        }
        return false;
    }

    // 字节位置 → 字符下标（对外的 start/end/find 都用字符下标，和 String.size() 一致）
    private int _charIndex(string s, int bytePos) {
        int n = 0;
        int i = 0;
        while (i < bytePos && i < s.byteSize()) {
            i = i + self._utf8CharLen((char)s.byteAt(i));
            n = n + 1;
        }
        return n;
    }

    /-
    Index where the first match starts, or -1 when there is none.
    第一处匹配的起始下标，没有匹配时返回 -1。
    -/
    public int find(string s) {
        int start = 0;
        while (start <= s.byteSize()) {
            self._resetGroups();
            self._gStart[0] = start;
            int end = 0;
            if (self._matchTokens(self.tokens, 0, s, start, ref end)) {
                self._gEnd[0] = end;
                return self._charIndex(s, start);
            }
            start = start + 1;
        }
        return -1;
    }

    /-
    Every match, each with its captured groups.
    所有匹配，每个都带着自己的捕获组。
    返回：
     - FinalList<Match>：匹配结果列表
    -/
    public FinalList<Match> findMatches(string s) {
        FinalList<Match> result = {};
        int start = 0;
        while (start <= s.byteSize()) {
            self._resetGroups();
            self._gStart[0] = start;
            int end = 0;
            if (self._matchTokens(self.tokens, 0, s, start, ref end)) {
                self._gEnd[0] = end;

                Match m = new Match();
                m.start = self._charIndex(s, start);
                m.end   = self._charIndex(s, end);

                int gi = 0;
                while (gi < self._gStart.size()) {
                    int gs = self._gStart[gi];
                    int ge = self._gEnd[gi];
                    if (gs >= 0 && ge >= 0 && ge >= gs) {
                        string sub = "";
                        int j = gs;
                        while (j < ge) {
                            sub = sub + string((char)s.byteAt(j));
                            j = j + 1;
                        }
                        m.groups.add(sub);
                    } else {
                        m.groups.add("");
                    }
                    gi = gi + 1;
                }

                gi = 1;
                while (gi < self._gStart.size()) {
                    if (gi - 1 < self._groupNames.size()) {
                        string nm = self._groupNames[gi - 1];
                        if (nm != "") {
                            m.named.add(nm, m.groups[gi]);
                        }
                    }
                    gi = gi + 1;
                }

                result.add(m);

                if (end == start) {
                    start = start + 1;
                } else {
                    start = end;
                }
            } else {
                start = start + 1;
            }
        }
        return result;
    }

    /-
    Every matched substring, which is group 0 of each match.
    所有匹配到的字符串，也就是每处的第 0 组。
    返回：
     - FinalList<string>：匹配文本列表
    -/
    public FinalList<string> findAll(string s) {
        FinalList<string> result = {};
        FinalList<Match> ms = self.findMatches(s);
        foreach (Match m; m in ms) {
            result.add(m.groups[0]);
        }
        return result;
    }

    // ===================== 替换 =====================
    private string _expandReplacement(string replacement, string s) {
        string out = "";
        int i = 0;
        int n = replacement.byteSize();
        while (i < n) {
            char c = replacement[i];
            if (c == '$' && i + 1 < n) {
                char d = replacement[i + 1];
                if (d >= '0' && d <= '9') {
                    int gi = int(d) - int('0');
                    if (gi >= 0 && gi < self._gStart.size()) {
                        int gs = self._gStart[gi];
                        int ge = self._gEnd[gi];
                        if (gs >= 0 && ge >= 0 && ge >= gs) {
                            int j = gs;
                            while (j < ge) {
                                out = out + string((char)s.byteAt(j));
                                j = j + 1;
                            }
                        }
                    }
                    i = i + 2;
                    continue;
                }
                if (d == '{') {
                    int j = i + 2;
                    string nm = "";
                    while (j < n && replacement[j] != '}') {
                        nm = nm + string(replacement[j]);
                        j = j + 1;
                    }
                    if (j < n && nm != "") {
                        if (self._namedGroups.contains(nm)) {
                            int gi = self._namedGroups[nm];
                            int gs = self._gStart[gi];
                            int ge = self._gEnd[gi];
                            if (gs >= 0 && ge >= 0 && ge >= gs) {
                                int k = gs;
                                while (k < ge) {
                                    out = out + string((char)s.byteAt(k));
                                    k = k + 1;
                                }
                            }
                        }
                        i = j + 1;
                        continue;
                    }
                }
            }
            out = out + string(c);
            i = i + 1;
        }
        return out;
    }

    /-
    Replaces every match using the replacement template.
    用替换模板换掉所有匹配。
    参数：
     - s (string)：原文本
     - replacement (string)：模板，可以用 $0、$1、${name}
    返回：
     - string：替换后的文本
    -/
    public string replaceAll(string s, string replacement) {
        string result = "";
        int start = 0;
        while (start <= s.byteSize()) {
            self._resetGroups();
            self._gStart[0] = start;
            int end = 0;
            if (self._matchTokens(self.tokens, 0, s, start, ref end)) {
                self._gEnd[0] = end;
                result = result + self._expandReplacement(replacement, s);
                if (end == start) {
                    if (start < s.byteSize()) {
                        result = result + string((char)s.byteAt(start));
                    }
                    start = start + 1;
                } else {
                    start = end;
                }
            } else {
                if (start < s.byteSize()) {
                    result = result + string((char)s.byteAt(start));
                }
                start = start + 1;
            }
        }
        return result;
    }

    /-
    Replaces only the first match.
    只替换第一处匹配。
    参数：
     - s (string)：原文本
     - replacement (string)：模板，可以用 $0、$1、${name}
    返回：
     - string：替换后的文本
    -/
    public string replaceFirst(string s, string replacement) {
        string result = "";
        int start = 0;
        bool done = false;
        while (start <= s.byteSize()) {
            self._resetGroups();
            self._gStart[0] = start;
            int end = 0;
            if (!done && self._matchTokens(self.tokens, 0, s, start, ref end)) {
                self._gEnd[0] = end;
                result = result + self._expandReplacement(replacement, s);
                done = true;
                if (end == start) {
                    if (start < s.byteSize()) {
                        result = result + string((char)s.byteAt(start));
                    }
                    start = start + 1;
                } else {
                    start = end;
                }
            } else {
                if (start < s.byteSize()) {
                    result = result + string((char)s.byteAt(start));
                }
                start = start + 1;
            }
        }
        return result;
    }
}

// ===================== 顶层便捷函数 =====================

/-
One-shot full match, no Regex object needed.
不用自己 new Regex，直接做完整匹配。
参数：
 - pattern (string)：正则模式
 - s (string)：要检查的文本
返回：
 - bool：是否完全匹配
-/
bool fullMatch(string pattern, string s) {
    return new Regex(pattern).fullMatch(s);
}

/-
One-shot search for a match anywhere.
不用建对象，直接在文本里找一处匹配。
参数：
 - pattern (string)：正则模式
 - s (string)：要搜索的文本
返回：
 - bool：是否找到匹配
-/
bool search(string pattern, string s) {
    return new Regex(pattern).search(s);
}

/-
One-shot search that returns the start index, or -1.
直接返回第一处匹配的起始下标，没有则返回 -1。
-/
int find(string pattern, string s) {
    return new Regex(pattern).find(s);
}

/-
One-shot version of findAll.
findAll 的快捷版本。
参数：
 - pattern (string)：正则模式
 - s (string)：要搜索的文本
返回：
 - FinalList<string>：所有匹配到的文本
-/
FinalList<string> findAll(string pattern, string s) {
    return new Regex(pattern).findAll(s);
}

/-
One-shot version of findMatches.
findMatches 的快捷版本。
参数：
 - pattern (string)：正则模式
 - s (string)：要搜索的文本
返回：
 - FinalList<Match>：所有匹配结果
-/
FinalList<Match> findMatches(string pattern, string s) {
    return new Regex(pattern).findMatches(s);
}

/-
One-shot replace of every match.
一次性替换所有匹配。
参数：
 - pattern (string)：正则模式
 - s (string)：原文本
 - replacement (string)：替换模板
返回：
 - string：替换后的文本
-/
string replaceAll(string pattern, string s, string replacement) {
    return new Regex(pattern).replaceAll(s, replacement);
}

/-
One-shot replace of only the first match.
一次性只替换第一处匹配。
参数：
 - pattern (string)：正则模式
 - s (string)：原文本
 - replacement (string)：替换模板
返回：
 - string：替换后的文本
-/
string replaceFirst(string pattern, string s, string replacement) {
    return new Regex(pattern).replaceFirst(s, replacement);
}