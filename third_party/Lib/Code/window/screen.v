/-
## Screen (module)
A tiny screen/scene scaffold for Vox Window: one Screen is one scene with start, update and exit hooks,
and a ScreenGroup drives a whole bunch of them together.

Vox Window 里的小小「屏幕」骨架：一个 Screen 就是带 start、update、exit 的一段场景，
ScreenGroup 则能把好几个屏幕收在一起统一驱动 😊
-/

/-
One screen (one scene) of your game or app: subclass it and fill in start, update and exit,
and the window will call those three hooks at the right moments.

游戏或应用里的一个「屏幕」（也就是一个场景）：继承它，写好 start、update 和 exit，
窗口就会在合适的时机自动调用这三个钩子。
-/
class Screen {
    self _init_();

    /-
    Called once when this screen becomes active — set things up here.
    The base version does nothing, so override it.

    这个屏幕被激活时调用一次，适合在这里做初始化。
    基类版本什么也不做，按需要重写就好。
    -/
    void start() {
        /- call at the beginning -/
    }

    /-
    Called every frame while this screen is active — move and redraw things here.
    The base version does nothing, so override it.

    屏幕处于激活状态时每一帧都会调用，适合在这里做移动和重绘。
    基类版本什么也不做，按需要重写就好。
    -/
    void update() {
        /- call at the updating -/
    }

    /-
    Called once when this screen is left — clean up files, timers or state here.
    The base version does nothing, so override it.

    离开这个屏幕时调用一次，适合在这里清理文件、计时器或状态。
    基类版本什么也不做，按需要重写就好。
    -/
    void exit() {
        /- call at the exitting -/
    }
}

/-
A little collection of screens that you can start, update and exit as one.
Handy when several scenes should share the same frame loop.

把多个屏幕收在一起的小容器，可以一起 start、update 和 exit。
几个场景共用同一个帧循环时特别方便 🐢
-/
class ScreenGroup {
    private List<Screen> _screens = [];
    private bool _isOn = false;

    self _init_() {
        self._screens = [];
        self._isOn = false;
    }

    /-
    Add one or more screens to the group, in the order you pass them.
    Args:
     - screens (*Screen): the screens to add, passed as a variadic list.

    把一个或多个屏幕加进这个组，顺序就按你传入的顺序。
    参数：
     - screens (*Screen)：要加入的屏幕，可以一次传多个。
    -/
    void add(/, *Screen screens) {
        foreach (Screen? screen; screen in screens)
            self._screens.add(screen);
    }

    /-
    Take one or more screens back out of the group.
    Args:
     - screens (*Screen): the screens to remove, passed as a variadic list.

    把一个或多个屏幕从组里移除。
    参数：
     - screens (*Screen)：要移除的屏幕，可以一次传多个。
    -/
    void remove(/, *Screen screens) {
        foreach (Screen screen; screen in screens)
            self._screens.remove(screen);
    }

    /-
    Mark the group as on, then let every screen know it is starting.

    把组标记为已开启，再通知组里每个屏幕「要开始了」。
    -/
    void start() {
        self._isOn = true;
        foreach (Screen screen; screen in self._screens)
            screen.start();
    }

    /-
    Update every screen in the group, in the order they were added.

    按加入顺序依次更新组里的每个屏幕。
    -/
    void update() {
        foreach (Screen screen; screen in self._screens)
            screen.update();
    }

    /-
    Mark the group as off, then let every screen know it is exiting.

    把组标记为已关闭，再通知组里每个屏幕「要退出了」。
    -/
    void exit() {
        self._isOn = false;
        foreach (Screen screen; screen in self._screens)
            screen.exit();
    }

    /-
    Check whether the group is currently running.
    Returns:
     - bool: true after start() and before exit(), otherwise false.

    看看这个组现在是不是开着。
    返回：
     - bool：start() 之后、exit() 之前为 true，其余时候为 false。
    -/
    bool isOn() const { return self._isOn; }
}
