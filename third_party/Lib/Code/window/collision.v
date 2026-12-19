/-
## Collision (module) / 碰撞检测模块

2D collision helpers for Vox Window: points, rectangles, circles, ellipses,
line segments, triangles and capsules.

Vox Window 的二维碰撞检测：点、矩形、圆、椭圆、线段、三角形和胶囊体。

Import explicitly:

```vox
using Code.window.collision;
```

碰撞函数不会随 `using Code.window;` 一起导入，必须显式写：
`using Code.window.collision;`，然后通过 `collision.` 访问。
-/

/- ============================================================
   Basic point / rectangle / circle tests
   ============================================================ -/

/-
Checks whether a point lies inside a rectangle (edges count as inside).
判断点是否在矩形内（包含边界）。
-/
bool isCollisionPointRect(int px, int py, int rx, int ry, int rw, int rh) {
	return px >= rx && px <= rx + rw && py >= ry && py <= ry + rh;
}

/-
Checks whether two rectangles overlap. Rectangles that only touch an edge or
corner do not count as overlapping; use isCollisionRectRectTouching for that.
判断两个矩形是否重叠；只接触边或角不算重叠，需要接触判定请用 isCollisionRectRectTouching。
-/
bool isCollisionRectRect(int x1, int y1, int w1, int h1, int x2, int y2, int w2, int h2) {
	return x1 < x2 + w2 && x1 + w1 > x2 && y1 < y2 + h2 && y1 + h1 > y2;
}

/-
Checks whether two rectangles overlap or touch at an edge/corner.
判断两个矩形是否重叠或接触（边或角接触也算）。
-/
bool isCollisionRectRectTouching(int x1, int y1, int w1, int h1, int x2, int y2, int w2, int h2) {
	return x1 <= x2 + w2 && x1 + w1 >= x2 && y1 <= y2 + h2 && y1 + h1 >= y2;
}

/-
Checks whether a point lies inside or on a circle.
判断点是否在圆内或圆周上。
-/
bool isCollisionPointCircle(double px, double py, double cx, double cy, double r) {
	if (r < 0.0) r = -r;
	double dx = px - cx;
	double dy = py - cy;
	return dx * dx + dy * dy <= r * r;
}

/-
Checks whether two circles overlap or touch.
判断两个圆是否重叠或相切。
-/
bool isCollisionCircleCircle(int x1, int y1, int r1, int x2, int y2, int r2) {
	int dx = x1 - x2;
	int dy = y1 - y2;
	int r = r1 + r2;
	return (dx * dx + dy * dy) <= (r * r);
}

/-
Checks whether a circle overlaps or touches a rectangle.
判断圆与矩形是否重叠或接触。
-/
bool isCollisionCircleRect(double cx, double cy, double r,
                           double rx, double ry, double rw, double rh) {
	if (r < 0.0) r = -r;
	if (rw < 0.0) { rx += rw; rw = -rw; }
	if (rh < 0.0) { ry += rh; rh = -rh; }
	double nx = cx;
	if (nx < rx) nx = rx;
	else if (nx > rx + rw) nx = rx + rw;
	double ny = cy;
	if (ny < ry) ny = ry;
	else if (ny > ry + rh) ny = ry + rh;
	double dx = cx - nx;
	double dy = cy - ny;
	return dx * dx + dy * dy <= r * r;
}

/-
Same as isCollisionCircleRect, with the rectangle passed first.
与 isCollisionCircleRect 相同，只是矩形参数在前。
-/
bool isCollisionRectCircle(double rx, double ry, double rw, double rh,
                           double cx, double cy, double r) {
	return isCollisionCircleRect(cx, cy, r, rx, ry, rw, rh);
}

/-
Checks whether a point lies inside or on an axis-aligned ellipse.
判断点是否在轴对齐椭圆内或边界上。
-/
bool isCollisionPointEllipse(double px, double py,
                             double cx, double cy, double rx, double ry) {
	if (rx < 0.0) rx = -rx;
	if (ry < 0.0) ry = -ry;
	double dx = px - cx;
	double dy = py - cy;
	if (rx == 0.0 && ry == 0.0) return dx == 0.0 && dy == 0.0;
	if (rx == 0.0) {
		if (dx != 0.0) return false;
		return dy >= -ry && dy <= ry;
	}
	if (ry == 0.0) {
		if (dy != 0.0) return false;
		return dx >= -rx && dx <= rx;
	}
	double nx = dx / rx;
	double ny = dy / ry;
	return nx * nx + ny * ny <= 1.0;
}

/-
Checks whether the first rectangle is completely inside the second.
判断第一个矩形是否完全包含在第二个矩形内（允许边贴边）。
-/
bool isCollisionRectInsideRect(double x1, double y1, double w1, double h1,
                               double x2, double y2, double w2, double h2) {
	return x1 >= x2 && y1 >= y2 &&
	       x1 + w1 <= x2 + w2 && y1 + h1 <= y2 + h2;
}

/-
Checks whether the first circle is completely inside the second.
判断第一个圆是否完全包含在第二个圆内（允许内切）。
-/
bool isCollisionCircleInsideCircle(double x1, double y1, double r1,
                                   double x2, double y2, double r2) {
	if (r1 < 0.0) r1 = -r1;
	if (r2 < 0.0) r2 = -r2;
	if (r1 > r2) return false;
	double dx = x1 - x2;
	double dy = y1 - y2;
	double d = r2 - r1;
	return dx * dx + dy * dy <= d * d;
}

/- ============================================================
   Segments / lines
   ============================================================ -/

/-
Checks whether a point is within tolerance distance of a line segment.
tolerance is the allowed thickness around the segment; 0 checks exact contact.
判断点是否在线段 tolerance 距离内；tolerance 为线段两侧允许的厚度，0 表示恰好在线段上。
-/
bool isCollisionPointSegment(double px, double py,
                             double ax, double ay, double bx, double by,
                             double tolerance=0.0) {
	if (tolerance < 0.0) tolerance = -tolerance;
	double abx = bx - ax;
	double aby = by - ay;
	double apx = px - ax;
	double apy = py - ay;
	double len2 = abx * abx + aby * aby;
	double t = 0.0;
	if (len2 > 0.0) {
		t = (apx * abx + apy * aby) / len2;
		if (t < 0.0) t = 0.0;
		else if (t > 1.0) t = 1.0;
	}
	double qx = ax + abx * t;
	double qy = ay + aby * t;
	double dx = px - qx;
	double dy = py - qy;
	return dx * dx + dy * dy <= tolerance * tolerance;
}

/-
Alias of isCollisionPointSegment for treating the segment as a line.
isCollisionPointSegment 的别名，把线段当作“线”使用。
-/
bool isCollisionPointLine(double px, double py,
                          double ax, double ay, double bx, double by,
                          double tolerance=0.0) {
	return isCollisionPointSegment(px, py, ax, ay, bx, by, tolerance);
}

/-
Checks whether two line segments intersect or touch, including collinear overlaps.
判断两条线段是否相交或接触，包含共线重叠。
-/
bool isCollisionSegmentSegment(double ax, double ay, double bx, double by,
                               double cx, double cy, double dx, double dy) {
	double abx = bx - ax;
	double aby = by - ay;
	double cdx = dx - cx;
	double cdy = dy - cy;
	double d1 = abx * (cy - ay) - aby * (cx - ax);
	double d2 = abx * (dy - ay) - aby * (dx - ax);
	double d3 = cdx * (ay - cy) - cdy * (ax - cx);
	double d4 = cdx * (by - cy) - cdy * (bx - cx);
	if (((d1 > 0.0 && d2 < 0.0) || (d1 < 0.0 && d2 > 0.0)) &&
	    ((d3 > 0.0 && d4 < 0.0) || (d3 < 0.0 && d4 > 0.0))) {
		return true;
	}
	double eps = 0.000000001;
	double minabx = ax < bx ? ax : bx;
	double maxabx = ax > bx ? ax : bx;
	double minaby = ay < by ? ay : by;
	double maxaby = ay > by ? ay : by;
	if (d1 >= -eps && d1 <= eps &&
	    cx >= minabx - eps && cx <= maxabx + eps &&
	    cy >= minaby - eps && cy <= maxaby + eps) return true;
	if (d2 >= -eps && d2 <= eps &&
	    dx >= minabx - eps && dx <= maxabx + eps &&
	    dy >= minaby - eps && dy <= maxaby + eps) return true;
	double mincdx = cx < dx ? cx : dx;
	double maxcdx = cx > dx ? cx : dx;
	double mincdy = cy < dy ? cy : dy;
	double maxcdy = cy > dy ? cy : dy;
	if (d3 >= -eps && d3 <= eps &&
	    ax >= mincdx - eps && ax <= maxcdx + eps &&
	    ay >= mincdy - eps && ay <= maxcdy + eps) return true;
	if (d4 >= -eps && d4 <= eps &&
	    bx >= mincdx - eps && bx <= maxcdx + eps &&
	    by >= mincdy - eps && by <= maxcdy + eps) return true;
	return false;
}

/-
Alias of isCollisionSegmentSegment for treating the segments as lines.
isCollisionSegmentSegment 的别名，把线段当作“线”使用。
-/
bool isCollisionLineLine(double ax, double ay, double bx, double by,
                         double cx, double cy, double dx, double dy) {
	return isCollisionSegmentSegment(ax, ay, bx, by, cx, cy, dx, dy);
}

/-
Checks whether a line segment intersects or touches a rectangle.
判断线段是否与矩形相交或接触。
-/
bool isCollisionSegmentRect(double ax, double ay, double bx, double by,
                            double rx, double ry, double rw, double rh) {
	if (rw < 0.0) { rx += rw; rw = -rw; }
	if (rh < 0.0) { ry += rh; rh = -rh; }
	if (ax >= rx && ax <= rx + rw && ay >= ry && ay <= ry + rh) return true;
	if (bx >= rx && bx <= rx + rw && by >= ry && by <= ry + rh) return true;
	if (isCollisionSegmentSegment(ax, ay, bx, by,
	                              rx, ry, rx + rw, ry)) return true;
	if (isCollisionSegmentSegment(ax, ay, bx, by,
	                              rx + rw, ry, rx + rw, ry + rh)) return true;
	if (isCollisionSegmentSegment(ax, ay, bx, by,
	                              rx + rw, ry + rh, rx, ry + rh)) return true;
	if (isCollisionSegmentSegment(ax, ay, bx, by,
	                              rx, ry + rh, rx, ry)) return true;
	return false;
}

/-
Alias of isCollisionSegmentRect treating the segment as a line.
isCollisionSegmentRect 的别名，把线段当作“线”使用。
-/
bool isCollisionLineRect(double ax, double ay, double bx, double by,
                         double rx, double ry, double rw, double rh) {
	return isCollisionSegmentRect(ax, ay, bx, by, rx, ry, rw, rh);
}

/-
Checks whether a line segment intersects or touches a circle.
判断线段是否与圆相交或接触。
-/
bool isCollisionSegmentCircle(double ax, double ay, double bx, double by,
                              double cx, double cy, double r) {
	if (r < 0.0) r = -r;
	return isCollisionPointSegment(cx, cy, ax, ay, bx, by, r);
}

/-
Alias of isCollisionSegmentCircle treating the segment as a line.
isCollisionSegmentCircle 的别名，把线段当作“线”使用。
-/
bool isCollisionLineCircle(double ax, double ay, double bx, double by,
                           double cx, double cy, double r) {
	return isCollisionSegmentCircle(ax, ay, bx, by, cx, cy, r);
}

/- ============================================================
   Triangles / capsules
   ============================================================ -/

/-
Checks whether a point lies inside or on a triangle.
判断点是否在三角形内或边界上。
-/
bool isCollisionPointTriangle(double px, double py,
                              double ax, double ay, double bx, double by,
                              double cx, double cy) {
	double area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
	if (area >= -0.000000001 && area <= 0.000000001) {
		if (isCollisionPointSegment(px, py, ax, ay, bx, by, 0.000001)) return true;
		if (isCollisionPointSegment(px, py, bx, by, cx, cy, 0.000001)) return true;
		if (isCollisionPointSegment(px, py, cx, cy, ax, ay, 0.000001)) return true;
		return false;
	}
	double c1 = (bx - ax) * (py - ay) - (by - ay) * (px - ax);
	double c2 = (cx - bx) * (py - by) - (cy - by) * (px - bx);
	double c3 = (ax - cx) * (py - cy) - (ay - cy) * (px - cx);
	bool hasNeg = c1 < 0.0 || c2 < 0.0 || c3 < 0.0;
	bool hasPos = c1 > 0.0 || c2 > 0.0 || c3 > 0.0;
	return !(hasNeg && hasPos);
}

/-
Checks whether two triangles overlap or touch.
判断两个三角形是否重叠或接触。
-/
bool isCollisionTriangleTriangle(double ax, double ay, double bx, double by, double cx, double cy,
                                 double dx, double dy, double ex, double ey, double fx, double fy) {
	if (isCollisionSegmentSegment(ax, ay, bx, by, dx, dy, ex, ey)) return true;
	if (isCollisionSegmentSegment(ax, ay, bx, by, ex, ey, fx, fy)) return true;
	if (isCollisionSegmentSegment(ax, ay, bx, by, fx, fy, dx, dy)) return true;
	if (isCollisionSegmentSegment(bx, by, cx, cy, dx, dy, ex, ey)) return true;
	if (isCollisionSegmentSegment(bx, by, cx, cy, ex, ey, fx, fy)) return true;
	if (isCollisionSegmentSegment(bx, by, cx, cy, fx, fy, dx, dy)) return true;
	if (isCollisionSegmentSegment(cx, cy, ax, ay, dx, dy, ex, ey)) return true;
	if (isCollisionSegmentSegment(cx, cy, ax, ay, ex, ey, fx, fy)) return true;
	if (isCollisionSegmentSegment(cx, cy, ax, ay, fx, fy, dx, dy)) return true;
	if (isCollisionPointTriangle(ax, ay, dx, dy, ex, ey, fx, fy)) return true;
	if (isCollisionPointTriangle(bx, by, dx, dy, ex, ey, fx, fy)) return true;
	if (isCollisionPointTriangle(cx, cy, dx, dy, ex, ey, fx, fy)) return true;
	if (isCollisionPointTriangle(dx, dy, ax, ay, bx, by, cx, cy)) return true;
	if (isCollisionPointTriangle(ex, ey, ax, ay, bx, by, cx, cy)) return true;
	if (isCollisionPointTriangle(fx, fy, ax, ay, bx, by, cx, cy)) return true;
	return false;
}

/-
Checks whether a triangle intersects or touches a rectangle.
判断三角形与矩形是否相交或接触。
-/
bool isCollisionTriangleRect(double ax, double ay, double bx, double by, double cx, double cy,
                             double rx, double ry, double rw, double rh) {
	if (rw < 0.0) { rx += rw; rw = -rw; }
	if (rh < 0.0) { ry += rh; rh = -rh; }
	if (ax >= rx && ax <= rx + rw && ay >= ry && ay <= ry + rh) return true;
	if (bx >= rx && bx <= rx + rw && by >= ry && by <= ry + rh) return true;
	if (cx >= rx && cx <= rx + rw && cy >= ry && cy <= ry + rh) return true;
	if (isCollisionSegmentRect(ax, ay, bx, by, rx, ry, rw, rh)) return true;
	if (isCollisionSegmentRect(bx, by, cx, cy, rx, ry, rw, rh)) return true;
	if (isCollisionSegmentRect(cx, cy, ax, ay, rx, ry, rw, rh)) return true;
	if (isCollisionPointTriangle(rx, ry, ax, ay, bx, by, cx, cy)) return true;
	if (isCollisionPointTriangle(rx + rw, ry, ax, ay, bx, by, cx, cy)) return true;
	if (isCollisionPointTriangle(rx + rw, ry + rh, ax, ay, bx, by, cx, cy)) return true;
	if (isCollisionPointTriangle(rx, ry + rh, ax, ay, bx, by, cx, cy)) return true;
	return false;
}

/-
Checks whether a triangle intersects or touches a circle.
判断三角形与圆是否相交或接触。
-/
bool isCollisionTriangleCircle(double ax, double ay, double bx, double by, double cx, double cy,
                               double ccx, double ccy, double r) {
	if (r < 0.0) r = -r;
	if (isCollisionPointTriangle(ccx, ccy, ax, ay, bx, by, cx, cy)) return true;
	if (isCollisionPointSegment(ccx, ccy, ax, ay, bx, by, r)) return true;
	if (isCollisionPointSegment(ccx, ccy, bx, by, cx, cy, r)) return true;
	if (isCollisionPointSegment(ccx, ccy, cx, cy, ax, ay, r)) return true;
	if (isCollisionPointSegment(ccx, ccy, ax, ay, ax, ay, r)) return true;
	if (isCollisionPointSegment(ccx, ccy, bx, by, bx, by, r)) return true;
	if (isCollisionPointSegment(ccx, ccy, cx, cy, cx, cy, r)) return true;
	return false;
}

/-
Checks whether a point lies in a capsule (a thick line segment with radius r).
判断点是否在胶囊体内（以线段为骨、半径 r 的圆角带）。
-/
bool isCollisionPointCapsule(double px, double py,
                             double ax, double ay, double bx, double by, double r) {
	if (r < 0.0) r = -r;
	return isCollisionPointSegment(px, py, ax, ay, bx, by, r);
}

/-
Checks whether a capsule and a circle overlap or touch.
判断胶囊体与圆是否重叠或接触。
-/
bool isCollisionCapsuleCircle(double ax, double ay, double bx, double by, double r,
                              double cx, double cy, double cr) {
	if (r < 0.0) r = -r;
	if (cr < 0.0) cr = -cr;
	return isCollisionSegmentCircle(ax, ay, bx, by, cx, cy, r + cr);
}
