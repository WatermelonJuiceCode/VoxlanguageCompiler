/-
## time (module)

Wall-clock time helpers: current time, date fields, formatting and sleeping. ⏰
Timestamps are plain integers — milliseconds by default, with a seconds version too.

## time（时间）
挂钟时间小工具：取当前时间、拆出年月日时分秒、格式化、睡觉。
时间戳就是普通整数，默认毫秒，也提供秒版本。
-/

using voxTimeFor;

extern {
    int64  vox_time_now();                              // 毫秒时间戳
    int64  vox_time_now_sec();                          // 秒时间戳
    int    vox_time_year(int64 ts);
    int    vox_time_month(int64 ts);                    // 1..12
    int    vox_time_day(int64 ts);                      // 1..31
    int    vox_time_hour(int64 ts);                     // 0..23
    int    vox_time_minute(int64 ts);                   // 0..59
    int    vox_time_second(int64 ts);                   // 0..59
    string vox_time_format(int64 ts, string pattern);   // strftime
    int64  vox_time_local_to_ms(int year, int month, int day, int hour, int minute, int second);
    int64  vox_time_utc_to_ms(int year, int month, int day, int hour, int minute, int second);
    void   vox_time_sleep(int ms);                      // 睡 ms 毫秒
}

// ---- 顶层便捷函数 ----
/-
Current Unix time in milliseconds.
当前 Unix 时间戳，单位毫秒。
返回：
 - int64：毫秒时间戳
-/
int64 now()    { return vox_time_now(); }
/-
Current Unix time in seconds.
当前 Unix 时间戳，单位秒。
返回：
 - int64：秒时间戳
-/
int64 nowSec() { return vox_time_now_sec(); }

/-
Year of a millisecond timestamp.
毫秒时间戳对应的年份。
参数：
 - ts (int64)：毫秒时间戳
返回：
 - int：年份
-/
int year(int64 ts)   { return vox_time_year(ts);   }
/-
Month of a millisecond timestamp, 1 to 12.
毫秒时间戳对应的月份，1 到 12。
-/
int month(int64 ts)  { return vox_time_month(ts);  }
/-
Day of the month, 1 to 31.
毫秒时间戳对应的日，1 到 31。
-/
int day(int64 ts)    { return vox_time_day(ts);    }
/-
Hour of the day, 0 to 23.
毫秒时间戳对应的小时，0 到 23。
-/
int hour(int64 ts)   { return vox_time_hour(ts);   }
/-
Minute of the hour, 0 to 59.
分钟，0 到 59。
-/
int minute(int64 ts) { return vox_time_minute(ts); }
/-
Second of the minute, 0 to 59.
秒，0 到 59。
-/
int second(int64 ts) { return vox_time_second(ts); }

/-
Formats a timestamp with an strftime pattern, for example "%Y-%m-%d %H:%M:%S".
用 strftime 风格的模式格式化时间戳，比如 "%Y-%m-%d %H:%M:%S"。
参数：
 - ts (int64)：毫秒时间戳
 - pattern (string)：格式串
返回：
 - string：格式化后的文本
-/
string format(int64 ts, string pattern) { return vox_time_format(ts, pattern); }

/-
Sleeps for the given milliseconds.
睡指定毫秒。
参数：
 - ms (int)：毫秒数
-/
void sleep(int ms) { vox_time_sleep(ms); }

// ---- 日期时间构造与 ISO 解析 ----

private bool _timeIsLeap(int y) {
    return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}

private int _timeDaysInMonth(int y, int m) {
    if (m == 2) { return _timeIsLeap(y) ? 29 : 28; }
    if (m == 4 || m == 6 || m == 9 || m == 11) { return 30; }
    return 31;
}

private int _timeDec(string s, int start, int count) {
    if (start < 0 || start + count > s.byteSize()) { return -1; }
    int v = 0;
    int i = 0;
    while (i < count) {
        char c = (char)s.byteAt(start + i);
        if (c < '0' || c > '9') { return -1; }
        v = v * 10 + int(c) - int('0');
        i = i + 1;
    }
    return v;
}

private void _timeValidate(int y, int mo, int d, int h, int mi, int sec, string what) {
    if (y < 1 || y > 9999) { raise ValueException("time: invalid year in " + what); }
    if (mo < 1 || mo > 12) { raise ValueException("time: invalid month in " + what); }
    if (d < 1 || d > _timeDaysInMonth(y, mo)) { raise ValueException("time: invalid day in " + what); }
    if (h < 0 || h > 23 || mi < 0 || mi > 59 || sec < 0 || sec > 59) {
        raise ValueException("time: invalid time-of-day in " + what);
    }
}

/- 
Create a local-time millisecond timestamp from calendar fields.
Raises ValueException when a field is outside its valid range.
用年月日时分秒构造本地时区的毫秒时间戳；字段越界会抛 ValueException。
-/
int64 fromDateTime(int year, int month, int day, int hour, int minute, int second) {
    _timeValidate(year, month, day, hour, minute, second, "fromDateTime");
    return vox_time_local_to_ms(year, month, day, hour, minute, second);
}

/- 
Parse an ISO-8601-like date or date-time into a millisecond timestamp.
Accepts YYYY-MM-DD, optional T/space + HH:MM:SS, optional fractional seconds,
and optional Z or +HH:MM / -HH:MM timezone. Without a timezone the result is
local time; with a timezone the result is an absolute UTC-based timestamp.
解析本模块支持的 ISO-8601 风格日期时间：`YYYY-MM-DD`，可带 `T`/空格 + `HH:MM:SS`、
可选小数秒，以及可选 `Z` / `+HH:MM` / `-HH:MM` 时区；不带时区按本地时间解释。
格式或字段非法时抛 ValueException。
-/
int64 parse(string text) {
    if (text.byteSize() < 10) { raise ValueException("time: expected ISO date YYYY-MM-DD"); }
    char d4 = (char)text.byteAt(4);
    char d7 = (char)text.byteAt(7);
    if (d4 != '-' || d7 != '-') { raise ValueException("time: expected ISO date YYYY-MM-DD"); }
    int y = _timeDec(text, 0, 4);
    int mo = _timeDec(text, 5, 2);
    int d = _timeDec(text, 8, 2);
    if (y < 0 || mo < 0 || d < 0) { raise ValueException("time: invalid ISO date digits"); }
    int h = 0; int mi = 0; int sec = 0; int ms = 0;
    int pos = 10;
    bool hasTime = false;
    if (pos < text.byteSize() && ((char)text.byteAt(pos) == 'T' || (char)text.byteAt(pos) == 't' || (char)text.byteAt(pos) == ' ')) {
        pos = pos + 1;
        if (pos + 8 > text.byteSize()) { raise ValueException("time: expected HH:MM:SS"); }
        if ((char)text.byteAt(pos + 2) != ':' || (char)text.byteAt(pos + 5) != ':') {
            raise ValueException("time: expected HH:MM:SS");
        }
        h = _timeDec(text, pos, 2);
        mi = _timeDec(text, pos + 3, 2);
        sec = _timeDec(text, pos + 6, 2);
        if (h < 0 || mi < 0 || sec < 0) { raise ValueException("time: invalid time digits"); }
        pos = pos + 8;
        hasTime = true;
        if (pos < text.byteSize() && (char)text.byteAt(pos) == '.') {
            pos = pos + 1;
            int digits = 0;
            int mul = 100;
            while (pos < text.byteSize()) {
                char c = (char)text.byteAt(pos);
                if (c < '0' || c > '9') { break; }
                if (digits < 3) { ms = ms + (int(c) - int('0')) * mul; mul = mul / 10; }
                digits = digits + 1;
                pos = pos + 1;
            }
            if (digits == 0) { raise ValueException("time: expected fractional-second digits"); }
        }
    }
    int offsetSec = 0;
    bool hasZone = false;
    if (pos < text.byteSize()) {
        char z = (char)text.byteAt(pos);
        if (z == 'Z' || z == 'z') {
            hasZone = true; offsetSec = 0; pos = pos + 1;
        } else if (z == '+' || z == '-') {
            if (pos + 6 > text.byteSize() || (char)text.byteAt(pos + 3) != ':') {
                raise ValueException("time: expected timezone +HH:MM or -HH:MM");
            }
            int zh = _timeDec(text, pos + 1, 2);
            int zm = _timeDec(text, pos + 4, 2);
            if (zh < 0 || zm < 0 || zh > 23 || zm > 59) { raise ValueException("time: invalid timezone offset"); }
            offsetSec = zh * 3600 + zm * 60;
            if (z == '-') { offsetSec = -offsetSec; }
            hasZone = true; pos = pos + 6;
        } else {
            raise ValueException("time: unexpected characters after ISO date/time");
        }
    }
    if (pos != text.byteSize()) { raise ValueException("time: unexpected trailing characters in ISO date/time"); }
    if (!hasTime) { h = 0; mi = 0; sec = 0; }
    _timeValidate(y, mo, d, h, mi, sec, "parse");
    int64 base = 0;
    if (hasZone) {
        base = vox_time_utc_to_ms(y, mo, d, h, mi, sec) - int64(offsetSec) * 1000;
    } else {
        base = vox_time_local_to_ms(y, mo, d, h, mi, sec);
    }
    return base + ms;
}

// ---- 秒表 ----
/-
A tiny stopwatch that counts milliseconds since it started. ⏰
小秒表，记录从开始到现在过了多少毫秒。
-/
class Timer {
    private int64 initTime = 0;

    /-
    Creates a stopwatch and starts it right away.
    创建秒表并直接开始计时。
    -/
    self _init_() {
        self.initTime = now();
    }

    /-
    Restarts from zero.
    从零重新开始计时。
    -/
    void start() {
        self.initTime = now();
    }

    /-
    Milliseconds since the last start.
    距上次开始过了多少毫秒。
    返回：
     - int64：毫秒数
    -/
    int64 get() {
        return now() - self.initTime;
    }

    /-
    Same as start: restarts the stopwatch.
    和 start 一样，重新开始计时。
    -/
    void reset() {
        self.initTime = now();
    }
}