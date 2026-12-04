/-
## Turtle (module)
Turtle graphics for Vox Window: drive a pen around with forward, turnLeft and friends,
and every step is remembered so the whole trail can be redrawn later.

Vox Window 的海龟绘图模块：用 forward、turnLeft 这些指令指挥一支笔走动，
每一步都会被记下来，之后随时能把整条轨迹重画一遍 🐢
-/

using Code.window;
using voxWindowFor;

// 声明底层的数学函数
extern {
    double vox_math_sin(double x);
    double vox_math_cos(double x);
    double vox_math_pi();
}

// ★ 1. 改回 class，利用 Vox 底层指针传递的极高性能
/-
One straight stroke between two points, kept around so the trail can be redrawn later.
Usually made for you by Pen.goto(), but you can also build one by hand.

两点之间的一条直线段；把它记下来，是为了之后能把整条轨迹重画出来。
一般由 Pen.goto() 帮你创建，也可以自己动手 new 一个。
-/
class PenSegment {
    public double x1, y1, x2, y2;
    public window.Color color;
    public int thickness;

    public void _init_(double x1, double y1, double x2, double y2, window.Color c, int t) {
        self.x1 = x1; self.y1 = y1;
        self.x2 = x2; self.y2 = y2;
        self.color = c;
        self.thickness = t;
    }
}

// 海龟画笔 Pen
/-
The turtle itself: a pen with a position, a heading and a colour that remembers every step it takes.
Steer it with forward, backward, turnLeft and turnRight, then draw() the trail onto a window.

海龟绘图里的那支笔：有位置、有朝向、有颜色，还会记住自己走过的每一步。
用 forward、backward、turnLeft、turnRight 指挥它，最后用 draw() 把轨迹画到窗口上。
-/
class Pen {
    private double x, y;
    private double angle;     // 角度：0度朝右，90度朝下
    private double cursorSize = 6.0;
    private bool isDown;
    private bool isCursorShow = true;
    private window.Color color;
    private window.Color cursorColor;
    private int thickness;
    private List<PenSegment> path; // 历史轨迹记录

    public void _init_(double startX = 0.0, double startY = 0.0) {
        self.x = startX;
        self.y = startY;
        self.angle = 0.0;
        self.isDown = true;
        self.color = window.RGB(255, 255, 255);
        self.cursorColor = window.RGB(255, 100, 100);
        self.thickness = 2;
        self.path = [];
    }

    /-
    Put the pen down, so moving it leaves a trail.

    把笔放下来，之后再移动就会留下痕迹。
    -/
    public void penDown() { self.isDown = true; }

    /-
    Lift the pen up, so moving it leaves no trail.

    把笔抬起来，之后再移动就不会留下痕迹。
    -/
    public void penUp() { self.isDown = false; }

    /-
    Change the colour of the strokes you draw from now on.
    Args:
     - c (window.Color): the new pen colour.

    换掉之后画出的笔画要用的颜色。
    参数：
     - c (window.Color)：新的画笔颜色。
    -/
    public void setColor(window.Color c) { self.color = c; }

    /-
    Change the colour of the little cursor triangle.
    Args:
     - c (window.Color): the new cursor colour.

    换掉那个小光标三角形的颜色。
    参数：
     - c (window.Color)：新的光标颜色。
    -/
    public void setCursorColor(window.Color c) { self.cursorColor = c; }

    /-
    Change how big the little cursor triangle is.
    Args:
     - size (double): the cursor size in pixels.

    调整那个小光标三角形的大小。
    参数：
     - size (double)：光标大小，单位是像素。
    -/
    public void setCursorSize(double size) { self.cursorSize = size; }

    /-
    Show or hide the little cursor triangle.
    Args:
     - b (bool): true shows the cursor, false hides it.

    显示或隐藏那个小光标三角形。
    参数：
     - b (bool)：true 显示光标，false 隐藏光标。
    -/
    public void showCursor(bool b) { self.isCursorShow = b; }

    /-
    Change how thick the strokes are.
    Args:
     - t (int): the stroke width in pixels.

    调整笔画的粗细。
    参数：
     - t (int)：笔画宽度，单位是像素。
    -/
    public void setThickness(int t) { self.thickness = t; }

    /-
    Turn the pen clockwise by some degrees.
    Args:
     - val (double): how many degrees to turn; 0 points right and 90 points down.

    让画笔顺时针转一个角度。
    参数：
     - val (double)：要转的角度；0 度朝右，90 度朝下。
    -/
    public void turnRight(double val) { self.angle += val; }

    /-
    Turn the pen counter-clockwise by some degrees.
    Args:
     - val (double): how many degrees to turn back.

    让画笔逆时针转一个角度。
    参数：
     - val (double)：要往回转的角度。
    -/
    public void turnLeft(double val) { self.angle -= val; }

    /-
    Walk forward along the current heading, leaving a trail when the pen is down.
    Args:
     - val (double): how far to walk, in pixels.

    沿着当前朝向前进，笔放下时会留下一道痕迹。
    参数：
     - val (double)：前进的距离，单位是像素。
    -/
    public void forward(double val) {
        double rad = self.angle * vox_math_pi() / 180.0;
        double nx = self.x + val * vox_math_cos(rad);
        double ny = self.y + val * vox_math_sin(rad);
        self.goto(nx, ny);
    }

    /-
    Walk backward along the current heading.
    Args:
     - val (double): how far to walk back, in pixels.

    沿着当前朝向往后退。
    参数：
     - val (double)：后退的距离，单位是像素。
    -/
    public void backward(double val) { self.forward(-val); }

    /-
    Jump straight to a point, leaving a trail when the pen is down.
    Args:
     - newX (double): the x position to jump to.
     - newY (double): the y position to jump to.

    直接跳到某个点，笔放下时会留下一条直线痕迹。
    参数：
     - newX (double)：要跳到的 x 坐标。
     - newY (double)：要跳到的 y 坐标。
    -/
    public void goto(double newX, double newY) {
        if (self.isDown) {
            // ★ 恢复使用 new 实例化 class
            self.path.add(new PenSegment(self.x, self.y, newX, newY, self.color, self.thickness));
        }
        self.x = newX;
        self.y = newY;
    }

    /-
    Wipe the remembered trail, but keep the pen's position, heading and colours.

    清空记下来的轨迹，但保留画笔的位置、朝向和颜色。
    -/
    public void clear() {
        self.path.clear();
    }

    // 将轨迹画到窗口上
    /-
    Paint the whole trail onto a window, plus the cursor triangle if it is shown.
    Args:
     - canvas (window.Window): the window to paint on.

    把整条轨迹画到一个窗口上；光标三角形开着的话也一并画上。
    参数：
     - canvas (window.Window)：要往哪个窗口上画。
    -/
    public void draw(window.Window canvas) {
        for (int i = 0; i < self.path.size(); i++) {
            PenSegment seg = self.path[i];
            window.Draw.line(canvas, (int)seg.x1, (int)seg.y1, (int)seg.x2, (int)seg.y2, seg.color, seg.thickness);
        }
        
        // 2. 绘制箭头光标（三角形）
        if (self.isCursorShow) {
            double rad = self.angle * vox_math_pi() / 180.0;
            double size = self.cursorSize;
            
            int tipX = (int)(self.x + vox_math_cos(rad) * size);
            int tipY = (int)(self.y + vox_math_sin(rad) * size);
            
            int leftX = (int)(self.x + vox_math_cos(rad + 2.35) * size);
            int leftY = (int)(self.y + vox_math_sin(rad + 2.35) * size);
            
            int rightX = (int)(self.x + vox_math_cos(rad - 2.35) * size);
            int rightY = (int)(self.y + vox_math_sin(rad - 2.35) * size);
            
            window.Draw.triangle(
                canvas, 
                (tipX, tipY), 
                (leftX, leftY), 
                (rightX, rightY), 
                self.cursorColor, 
                true, 1
            );
        }
    }

    void _startWith_() { self.isDown = true; }
    void _endWith_() { self.isDown = false; }
}
