/-
## timer (module)

A small start / stop stopwatch, measured in floating-point milliseconds. ⏰

## timer（秒表）
带 start / stop 的小秒表，用浮点毫秒计时。
-/

using voxTimeFor;
extern {
    int64 vox_time_now();
}

/-
A stopwatch with start / stop and a double-millisecond result.
可以 start / stop 的秒表，结果是 double 毫秒。
-/
class Timer {
    private double timer;
    private double startTime;
    private double endTime = 0.0;
    private bool isStart = false;
    private bool isEnd = false;

    /-
    Creates a stopwatch that has not started yet.
    创建一个还没开始计时的秒表。
    -/
    public self _init_() {
        self.timer = 0.0;
        self.startTime = 0.0;
        self.endTime = 0.0;
    }

    /-
    Starts (or restarts) the clock.
    开始（或重新开始）计时。
    -/
    public void start() {
        self.isStart = true;
        self.isEnd = false;
        self.startTime = vox_time_now();
        self.endTime = 0.0;
    }

    /-
    Elapsed time; after stop() it is the fixed start-to-stop duration.
    已过时间；stop() 之后就是开始到结束的固定时长。
    返回：
     - double：毫秒数
    -/
    public double get() {
        if (!self.isEnd && self.isStart) { return vox_time_now() - self.startTime; }
        if (self.isEnd) { return self.endTime - self.startTime; }
        return 0.0;
    }

    /-
    Stops the clock and freezes the elapsed time.
    停止计时，把已过时长固定下来。
    -/
    public void stop() {
        self.isStart = false;
        self.isEnd = true;
        self.endTime = vox_time_now();
    }
}
