/-
## UI (module)
A friendly toolbox of ready-made widgets for Vox windows: themes, buttons, inputs, checkboxes, dropdowns, labels, color pickers, message boxes, progress bars, sliders, switches, list boxes and virtual panels. Point them at a window and they draw themselves 😊

Vox 窗口的小型控件工具箱：主题、按钮、输入框、复选框、下拉框、标签、颜色选择器、消息框、进度条、滑动条、开关、列表框和虚拟窗口（面板）。把它们放进窗口，它们就会自己画出来。
-/

using voxWindowFor;
using Code;
using Code.window.*;
using Code.window.collision;

bool ui_dragging = false;
private int64 _panelCanvasHandle = 0;
private int _panelBodyX = 0;
private int _panelBodyY = 0;
private int _panelRelX = 0;
private int _panelRelY = 0;

extern {
	int64   vox_image_create_hsv_palette(int w, int h);
    int64   vox_image_create_value_bar(int w, int h, int r, int g, int b);
    void    vox_image_destroy_handle(int64 handle);
    void    vox_draw_image(int64 winHandle, int64 imgHandle, int x, int y, int w, int h);
	string  vox_system_messagebox(int64 winHandle, int type, string title, string message, List<string> buttons);
	string  vox_open_file_dialog(bool folder, List<string> extensions, string title);
	bool    vox_pump_os_messages();
}

/-
Colors and a corner radius shared by every widget. Create one with new UITheme() for the dark default, or try light() and modernDark() for other moods.

所有控件共用的一套配色和圆角。可以 new UITheme() 得到默认深色，也可以试试 light() 和 modernDark() 换个心情。
-/
class UITheme {
	public Color normalBg;
	public Color hoverBg;
	public Color activeBg;
	public Color disabledBg;
	public Color textColor;
	public Color disabledTextColor;
	public Color borderColor;
	public Color focusBorderColor;
	public Color selectionBg;
	public int borderRadius;

	public void _init_() {
		self.normalBg = RGB(45, 45, 48);
		self.hoverBg = RGB(62, 62, 66);
		self.activeBg = RGB(0, 122, 204);
		self.disabledBg = RGB(30, 30, 30);
		self.textColor = RGB(240, 240, 240);
		self.disabledTextColor = RGB(100, 100, 100);
		self.borderColor = RGB(80, 80, 80);
		self.focusBorderColor = RGB(0, 122, 204);
		self.selectionBg = RGBA(0, 122, 204, 160);
		self.borderRadius = 6;
	}

	public void _init_(Color normalBg, Color hoverBg, Color activeBg, Color textColor, int borderRadius=6) {
		self.normalBg = normalBg;
		self.hoverBg = hoverBg;
		self.activeBg = activeBg;
		self.disabledBg = RGB(30, 30, 30);
		self.textColor = textColor;
		self.disabledTextColor = RGB(128, 128, 128);
		self.borderColor = RGB(80, 80, 80);
		self.focusBorderColor = activeBg;
		self.selectionBg = RGBA(activeBg.r, activeBg.g, activeBg.b, 160);
		self.borderRadius = borderRadius;
	}

	/-
	Create a bright, soft theme for daytime use.
	Returns:
	 - UITheme: a light theme with blue highlights.

	创建一个明亮柔和的浅色主题，适合白天使用。
	返回：
	 - UITheme：带蓝色高光的浅色主题。
	-/
	public static UITheme light() {
		UITheme t = new UITheme();
		t.normalBg = RGB(245, 245, 247);
		t.hoverBg = RGB(230, 230, 235);
		t.activeBg = RGB(0, 120, 215);
		t.disabledBg = RGB(240, 240, 240);
		t.textColor = RGB(30, 30, 30);
		t.disabledTextColor = RGB(160, 160, 160);
		t.borderColor = RGB(205, 205, 210);
		t.focusBorderColor = RGB(0, 120, 215);
		t.selectionBg = RGBA(0, 120, 215, 120);
		t.borderRadius = 6;
		return t;
	}

	/-
	Create the default dark theme.
	Returns:
	 - UITheme: a dark theme with blue highlights.

	创建默认的深色主题。
	返回：
	 - UITheme：带蓝色高光的深色主题。
	-/
	public static UITheme dark() {
		return new UITheme();
	}

	/-
	Create a deep blue-gray theme with softer contrast and rounder corners.
	Returns:
	 - UITheme: a modern-looking dark theme.

	创建一个偏蓝灰的深色主题，对比更柔和，圆角也更大。
	返回：
	 - UITheme：更有现代感的深色主题。
	-/
	public static UITheme modernDark() {
		UITheme t = new UITheme();
		t.normalBg = RGB(30, 34, 42);
		t.hoverBg = RGB(43, 49, 60);
		t.activeBg = RGB(97, 175, 239);
		t.disabledBg = RGB(25, 28, 34);
		t.textColor = RGB(220, 223, 228);
		t.disabledTextColor = RGB(92, 99, 112);
		t.borderColor = RGB(60, 68, 83);
		t.focusBorderColor = RGB(97, 175, 239);
		t.selectionBg = RGBA(97, 175, 239, 140);
		t.borderRadius = 8;
		return t;
	}
}

UITheme defaultUITheme = new UITheme();

// 1. 按钮类 Button
/-
A clickable button that shows text, an image or an SVG, and reacts to hover and press.

一个可点击的按钮，可以显示文字、图片或 SVG，并随悬停和按下改变样子。
-/
class Button {
	public int x, y, w, h;
	public void setPosition(int x, int y) { self.x = x; self.y = y; }
	public int getX() { return self.x; }
	public int getY() { return self.y; }
	public void update(Window canvas) {}
	public string text;
	public bool enabled;
	public Image bgImage;
	public SVG bgSvg;
	public UITheme theme;
	public Font font;
	private bool simulatedClick;

	public void _init_(int x=0, int y=0, int width=120, int height=40, string text="", bool enabled=true) {
		self.x = x;
		self.y = y;
		self.w = width;
		self.h = height;
		self.text = text;
		self.enabled = enabled;
		self.bgImage = new Image();
		self.bgSvg = new SVG();
		self.theme = defaultUITheme;
		self.font = new Font();
		self.simulatedClick = false;
	}

	/-
	Choose the font used for the button label.
	Args:
	 - font (Font): the font to draw the text with.

	设置按钮文字使用的字体。
	参数：
	 - font (Font)：用来绘制文字的字体。
	-/
	public void setFont(Font font) {
		self.font = font;
	}

	/-
	Use an image as the button background. It wins over the theme background.
	Args:
	 - img (Image): the image to draw behind the label.

	把图片设为按钮背景，它会盖住主题背景。
	参数：
	 - img (Image)：画在文字后面的图片。
	-/
	public void setImage(Image img) {
		self.bgImage = img;
	}

	/-
	Use an SVG as the button background when no background image is set.
	Args:
	 - svgObj (SVG): the SVG to draw behind the label.

	在没有背景图片时，用 SVG 作为按钮背景。
	参数：
	 - svgObj (SVG)：画在文字后面的 SVG。
	-/
	public void setSvg(SVG svgObj) {
		self.bgSvg = svgObj;
	}

	/-
	Turn the button on or off. A disabled button ignores clicks and looks faded.
	Args:
	 - enabled (bool): true to allow clicks, false to block them.

	启用或禁用按钮。禁用后按钮会变淡，也不再响应点击。
	参数：
	 - enabled (bool)：true 允许点击，false 禁止点击。
	-/
	public void setEnabled(bool enabled) {
		self.enabled = enabled;
	}

	/-
	Pick the UITheme whose colors this button uses.
	Args:
	 - theme (UITheme): the theme to apply.

	选择这个按钮使用哪套 UITheme 配色。
	参数：
	 - theme (UITheme)：要应用的主题。
	-/
	public void setTheme(UITheme theme) {
		self.theme = theme;
	}

	/-
	Fire a click from code, handy for shortcuts and tests. Does nothing while the button is disabled.

	从代码里模拟一次点击，做快捷键或测试时很方便。按钮禁用时不会生效。
	-/
	public void click() {
		if (self.enabled) {
			self.simulatedClick = true;
		}
	}

	/-
	Check whether the mouse is over the button right now.
	Args:
	 - canvas (Window): the window being drawn.
	Returns:
	 - bool: true when the pointer is inside and the button is enabled.

	检查鼠标当前是否停在按钮上。
	参数：
	 - canvas (Window)：正在绘制的窗口。
	返回：
	 - bool：指针在按钮内且按钮启用时返回 true。
	-/
	public bool isHovered(Window canvas) {
		if (!self.enabled) return false;
		return collision.isCollisionPointRect(mouseX(canvas), mouseY(canvas), self.x, self.y, self.w, self.h);
	}

	/-
	Check whether the mouse is held down on the button.
	Args:
	 - canvas (Window): the window being drawn.
	Returns:
	 - bool: true while the button is hovered and the left button is held.

	检查鼠标是否正按在按钮上。
	参数：
	 - canvas (Window)：正在绘制的窗口。
	返回：
	 - bool：鼠标悬停在按钮上并且左键按住时为 true。
	-/
	public bool isPressed(Window canvas) {
		return self.isHovered(canvas) && pressed(MOUSE_LEFT);
	}

	/-
	Check whether the button was clicked this frame, including simulated clicks.
	Args:
	 - canvas (Window): the window being drawn.
	Returns:
	 - bool: true on the frame of a real or simulated click.

	检查这一帧里按钮是否被点击，模拟点击也算。
	参数：
	 - canvas (Window)：正在绘制的窗口。
	返回：
	 - bool：真实点击或模拟点击发生的那一帧返回 true。
	-/
	public bool isClicked(Window canvas) {
		if (self.simulatedClick) {
			self.simulatedClick = false;
			return true;
		}
		return self.isHovered(canvas) && keyDown(MOUSE_LEFT);
	}

	/-
	Draw the button background, border and label on the window.
	Args:
	 - canvas (Window): the window to draw on.

	在窗口上画出按钮的背景、边框和文字。
	参数：
	 - canvas (Window)：要绘制的窗口。
	-/
	public void draw(Window canvas) {
		bool hovered = self.isHovered(canvas);
		bool pressedState = self.isPressed(canvas);

		if (hovered) {
			setCursor(CURSOR_HAND);
		}

		if (self.bgImage.getHandle() != 0) {
			Draw.image(canvas, self.bgImage, self.x, self.y, self.w, self.h);
		} else if (self.bgSvg.getHandle() != 0) {
			Draw.svg(canvas, self.bgSvg, self.x, self.y, self.w, self.h);
		} else {
			Color bgColor = self.theme.normalBg;
			if (!self.enabled) {
				bgColor = self.theme.disabledBg;
			} else if (pressedState) {
				bgColor = self.theme.activeBg;
			} else if (hovered) {
				bgColor = self.theme.hoverBg;
			}

			Draw.roundRect(canvas, self.x, self.y, self.w, self.h, self.theme.borderRadius, bgColor, true);
			Draw.roundRect(canvas, self.x, self.y, self.w, self.h, self.theme.borderRadius, self.theme.borderColor, false, 1);
		}

		if (self.text.size() > 0) {
			Color txtColor = self.enabled ? self.theme.textColor : self.theme.disabledTextColor;
			int tWidth = Draw.measureText(canvas, self.text, self.font);
			int tx = self.x + (self.w - tWidth) / 2;
			if (tx < self.x + 6) tx = self.x + 6;
			int ty = self.y + (self.h - self.font.getSize()) / 2 - 2;
			Draw.text(canvas, self.text, tx, ty, txtColor, self.font);
		}
	}
}

// 2. 交互式文本输入框与多行文本域类 Input
/-
An editable text box for one line or many, with selection, undo and redo, password mode and read-only ranges 😊

一个可编辑的文本框，支持单行或多行、选中、撤销重做、密码模式和只读区间。
-/
class Input {
	public int x, y, w, h;  
	public void setPosition(int x, int y) { self.x = x; self.y = y; }
	public int getX() { return self.x; }
	public int getY() { return self.y; }
	public string text;  
	public string placeholder;  
	public bool isFocused;  
	public bool isPassword;  
	public bool isMultiLine;  
	public bool isReadOnly;  
	public int readOnlyStart;  
	public int readOnlyEnd;  
	
	public UITheme theme;  
	public Font font;  
	
	public int cursorIndex;  
	public int selectAnchor;  
	public int scrollOffset;  
	public int scrollY;  
	public int lineHeight;  
	public int blinkSpeed;  
	public int cursorWidth;  
	public Color cursorColor;  
	public Image cursorImage;  
	public SVG cursorSvg;  
	
	public bool allowSelectAll;  
	public bool allowUndoRedo;  
	public int tabSpaces;  
	
	private int64 historyHandle;  
	private int blinkTimer;  
	private bool isDragging;  
	
	public void _init_(int x=0, int y=0, int width=200, int height=40, string placeholder="请输入内容...", bool isMultiLine=false, bool allowSelectAll=true, bool allowUndoRedo=true, int tabSpaces=4) {  
		self.x = x;  
		self.y = y;  
		self.w = width;  
		self.h = height;  
		self.text = "";  
		self.placeholder = placeholder;  
		self.isFocused = false;  
		self.isPassword = false;  
		self.isMultiLine = isMultiLine;  
		self.isReadOnly = false;  
		self.readOnlyStart = -1;  
		self.readOnlyEnd = -1;  
		self.allowSelectAll = allowSelectAll;  
		self.allowUndoRedo = allowUndoRedo;  
		self.tabSpaces = tabSpaces;  
		self.theme = defaultUITheme;  
		self.font = new Font();  
		self.cursorIndex = 0;  
		self.selectAnchor = 0;  
		self.scrollOffset = 0;  
		self.scrollY = 0;  
		self.lineHeight = 26;  
		self.blinkSpeed = 60;  
		self.cursorWidth = 2;  
		self.cursorColor = RGB(240, 240, 240);  
		self.cursorImage = new Image();  
		self.cursorSvg = new SVG();  
		self.blinkTimer = 0;  
		self.isDragging = false;  
		self.historyHandle = vox_history_create();  
	}  
	
	/-
	Set the font and keep the line height in step with its size.
	Args:
	 - font (Font): the font to use.

	设置字体，并让行高跟着字号一起调整。
	参数：
	 - font (Font)：要使用的字体。
	-/
	public void setFont(Font font) {  
		self.font = font;  
		self.lineHeight = font.getSize() + 8;  
	}  
	
	/-
	Turn password mode on or off; when it is on, the text is drawn as asterisks.
	Args:
	 - pwd (bool): true to hide the text, false to show it.

	开关密码模式。开启后文字会显示成星号。
	参数：
	 - pwd (bool)：true 隐藏文字，false 显示文字。
	-/
	public void setPassword(bool pwd) {  
		self.isPassword = pwd;  
	}  
	
	/-
	Make the whole input read-only or editable again.
	Args:
	 - ro (bool): true to lock it, false to unlock it.

	把整个输入框设为只读，或者恢复可编辑。
	参数：
	 - ro (bool)：true 锁定，false 解锁。
	-/
	public void setReadOnly(bool ro) {  
		self.isReadOnly = ro;  
	}  
	
	/-
	Pick the UITheme used for colors and the border.
	Args:
	 - theme (UITheme): the theme to apply.

	选择输入框使用的配色和边框主题。
	参数：
	 - theme (UITheme)：要应用的主题。
	-/
	public void setTheme(UITheme theme) {  
		self.theme = theme;  
	}  
	
	/-
	Protect a range of characters, or clear that protection.
	Args:
	 - start (int): first protected character index.
	 - end (int): one past the last protected character.
	 - ro (bool): true to protect the range, false to clear it.

	保护一段字符不被修改，或者取消这段保护。
	参数：
	 - start (int)：受保护区间的起始下标。
	 - end (int)：受保护区间结束后的下一个下标。
	 - ro (bool)：true 保护该区间，false 取消保护。
	-/
	public void setReadOnlyRange(int start, int end, bool ro=true) {  
		if (ro) {  
		self.readOnlyStart = start;  
		self.readOnlyEnd = end;  
		} else {  
		self.readOnlyStart = -1;  
		self.readOnlyEnd = -1;  
		}  
	}  
	
	/-
	Tell whether a character position is locked by read-only mode or a protected range.
	Args:
	 - pos (int): the character index to test.
	Returns:
	 - bool: true when editing there is blocked.

	判断某个字符位置是不是被只读模式或保护区间锁住了。
	参数：
	 - pos (int)：要检查的字符下标。
	返回：
	 - bool：该位置不能编辑时返回 true。
	-/
	public bool isPosReadOnly(int pos) {  
		if (self.isReadOnly) return true;  
		if (self.readOnlyStart >= 0 && self.readOnlyEnd >= self.readOnlyStart) {  
		if (pos >= self.readOnlyStart && pos < self.readOnlyEnd) {  
			return true;  
		}  
		}  
		return false;  
	}  
	
	/-
	Tell whether a range touches a protected area, or the input is fully read-only.
	Args:
	 - start (int): range start index.
	 - end (int): range end index.
	Returns:
	 - bool: true when the range cannot be edited.

	判断一段区间是否碰到保护区域，或者整个输入框是否只读。
	参数：
	 - start (int)：区间起始下标。
	 - end (int)：区间结束下标。
	返回：
	 - bool：该区间不能编辑时返回 true。
	-/
	public bool isRangeReadOnly(int start, int end) {  
		if (self.isReadOnly) return true;  
		if (self.readOnlyStart >= 0 && self.readOnlyEnd >= self.readOnlyStart) {  
		if (start < self.readOnlyEnd && end > self.readOnlyStart) {  
			return true;  
		}  
		}  
		return false;  
	}  
	
	/-
	Set how fast the caret blinks. Zero keeps it solid.
	Args:
	 - speed (int): blink cycle length in frames; negative values become zero.

	设置光标闪烁速度。传 0 就让光标常亮。
	参数：
	 - speed (int)：闪烁周期（帧数），负数会当成 0。
	-/
	public void setBlinkSpeed(int speed) {  
		if (speed < 0) speed = 0;  
		self.blinkSpeed = speed;  
	}  
	
	/-
	Draw a custom image as the caret.
	Args:
	 - img (Image): the image to use for the caret.

	用一张自定义图片作为光标。
	参数：
	 - img (Image)：光标使用的图片。
	-/
	public void setCursorImage(Image img) {  
		self.cursorImage = img;  
	}  
	
	/-
	Draw a custom SVG as the caret.
	Args:
	 - svgObj (SVG): the SVG to use for the caret.

	用自定义 SVG 作为光标。
	参数：
	 - svgObj (SVG)：光标使用的 SVG。
	-/
	public void setCursorSvg(SVG svgObj) {  
		self.cursorSvg = svgObj;  
	}  
	
	/-
	Get the current text.
	Returns:
	 - string: everything in the box.

	获取当前文字。
	返回：
	 - string：输入框里的全部内容。
	-/
	public string getText() {  
		return self.text;  
	}  
	
	/-
	Replace the text and move the caret to the end. The change can be undone.
	Args:
	 - val (string): the new text.

	替换全部文字，并把光标移到末尾。这次修改可以撤销。
	参数：
	 - val (string)：新的文字。
	-/
	public void setText(string val) {  
		self.saveStateForUndo();  
		self.text = val;  
		int len = vox_text_char_count(self.text);  
		self.cursorIndex = len;  
		self.selectAnchor = len;  
	}  
	
	/-
	Get the caret position as a character index.
	Returns:
	 - int: the caret index.

	获取光标位置（字符下标）。
	返回：
	 - int：光标所在的下标。
	-/
	public int getCursorPos() {  
		return self.cursorIndex;  
	}  
	
	/-
	Move the caret to a character index, clamped to the text.
	Args:
	 - pos (int): where to put the caret.

	把光标移到指定字符位置，超出范围会自动收进文字范围内。
	参数：
	 - pos (int)：光标要放到的位置。
	-/
	public void setCursorPos(int pos) {  
		int total = vox_text_char_count(self.text);  
		if (pos < 0) pos = 0;  
		if (pos > total) pos = total;  
		self.cursorIndex = pos;  
		self.selectAnchor = pos;  
	}  
	
	/-
	Insert text at a character index. Protected positions are skipped.
	Args:
	 - index (int): where to insert; clamped to the text.
	 - insertText (string): the text to add.

	在指定字符位置插入文字，受保护的位置会跳过。
	参数：
	 - index (int)：插入位置，超出范围会自动收进文字范围内。
	 - insertText (string)：要插入的文字。
	-/
	public void insertAt(int index, string insertText) {  
		if (self.isPosReadOnly(index)) return;  
		self.saveStateForUndo();  
		int total = vox_text_char_count(self.text);  
		if (index < 0) index = 0;  
		if (index > total) index = total;  
		self.text = vox_text_insert(self.text, index, insertText);  
		int addLen = vox_text_char_count(insertText);  
		if (self.cursorIndex >= index) {  
		self.cursorIndex = self.cursorIndex + addLen;  
		self.selectAnchor = self.cursorIndex;  
		}  
	}  
	
	/-
	Check whether some text is selected.
	Returns:
	 - bool: true when the caret and the selection anchor differ.

	检查当前是否有选中文字。
	返回：
	 - bool：光标和选择锚点不同时返回 true。
	-/
	public bool hasSelection() {  
		return self.cursorIndex != self.selectAnchor;  
	}  
	
	/-
	Get the lower end of the selection.
	Returns:
	 - int: the selection start index.

	获取选区靠前的那个端点。
	返回：
	 - int：选区起始下标。
	-/
	public int getSelectionStart() {  
		return self.cursorIndex < self.selectAnchor ? self.cursorIndex : self.selectAnchor;  
	}  
	
	/-
	Get the higher end of the selection.
	Returns:
	 - int: the selection end index.

	获取选区靠后的那个端点。
	返回：
	 - int：选区结束下标。
	-/
	public int getSelectionEnd() {  
		return self.cursorIndex > self.selectAnchor ? self.cursorIndex : self.selectAnchor;  
	}  
	
	/-
	Select the whole text.

	选中全部文字。
	-/
	public void selectAll() {  
		self.selectAnchor = 0;  
		self.cursorIndex = vox_text_char_count(self.text);  
	}  
	
	private void saveStateForUndo() {  
		if (!self.allowUndoRedo) return;  
		vox_history_save(self.historyHandle, self.text, self.cursorIndex);  
	}  
	
	/-
	Step back through the edit history. Does nothing when undo is off or empty.

	撤销上一步编辑。撤销功能关闭或没有可撤销内容时不做任何事。
	-/
	public void undo() {  
		if (!self.allowUndoRedo || !vox_history_can_undo(self.historyHandle)) return;  
		self.text = vox_history_undo_text(self.historyHandle, self.text, self.cursorIndex);  
		self.cursorIndex = vox_history_undo_cursor(self.historyHandle);  
		self.selectAnchor = self.cursorIndex;  
	}  
	
	/-
	Step forward through the edit history. Does nothing when redo is off or empty.

	重做被撤销的编辑。重做功能关闭或没有可重做内容时不做任何事。
	-/
	public void redo() {  
		if (!self.allowUndoRedo || !vox_history_can_redo(self.historyHandle)) return;  
		self.text = vox_history_redo_text(self.historyHandle, self.text, self.cursorIndex);  
		self.cursorIndex = vox_history_redo_cursor(self.historyHandle);  
		self.selectAnchor = self.cursorIndex;  
	}  
	
	/-
	Erase the selected text, unless the selection is protected.

	删除选中的文字，除非选区受保护。
	-/
	public void deleteSelection() {  
		if (!self.hasSelection()) return;  
		int start = self.getSelectionStart();  
		int end = self.getSelectionEnd();  
		if (self.isRangeReadOnly(start, end)) return;  
		self.saveStateForUndo();  
		self.text = vox_text_erase(self.text, start, end);  
		self.cursorIndex = start;  
		self.selectAnchor = start;  
	}  
	
	private int getCharIndexAtMouse(Window canvas, int mx, int my) {  
		if (!self.isMultiLine) {  
		int relX = mx - (self.x + 8 - self.scrollOffset);  
		return vox_text_index_at_x(canvas.getHandle(), self.text, relX, self.font.getHandle());  
		} else {  
		int relY = my - (self.y + 6 - self.scrollY);  
		int lineCount = vox_text_get_line_count(self.text);  
		int clickedLine = relY / self.lineHeight;  
		if (clickedLine < 0) clickedLine = 0;  
		if (clickedLine >= lineCount) clickedLine = lineCount - 1;  
	
		string curL = vox_text_get_line(self.text, clickedLine);  
		int relX = mx - (self.x + 8 - self.scrollOffset);  
		int colIdx = vox_text_index_at_x(canvas.getHandle(), curL, relX, self.font.getHandle());  
	
		int charAcc = 0;  
		for (int i = 0; i < clickedLine; i++) {  
			charAcc = charAcc + vox_text_char_count(vox_text_get_line(self.text, i)) + 1;  
		}  
		return charAcc + colIdx;  
		}  
	}  
	
	/-
	Handle mouse and keyboard for this frame, then draw the input.
	Args:
	 - canvas (Window): the window being drawn.

	处理这一帧的鼠标和键盘输入，然后画出输入框。
	参数：
	 - canvas (Window)：正在绘制的窗口。
	-/
	public void update(Window canvas) {
		int mx = mouseX(canvas);
		int my = mouseY(canvas);
		bool hovered = collision.isCollisionPointRect(mx, my, self.x, self.y, self.w, self.h);
	
		if (hovered) {  
			setCursor(CURSOR_IBEAM);  
		}  
	
		// ★ 加锁，防止在其他地方拖拽时误触焦点
		if (keyDown(MOUSE_LEFT) && !ui_dragging) {  
			if (hovered) {
				ui_dragging = true; // 锁定全局鼠标
				self.isFocused = true;  
				self.isDragging = true;  
				int idx = self.getCharIndexAtMouse(canvas, mx, my);  
				self.cursorIndex = idx;  
				if (!pressed(KEY_SHIFT)) {  
					self.selectAnchor = idx;  
				}  
			} else {
                // ★ 如果鼠标点在了输入框外面，强制取消焦点
                self.isFocused = false;
                self.isDragging = false;
            }
		}  
	
		if (pressed(MOUSE_LEFT) && self.isDragging) {  
			int idx = self.getCharIndexAtMouse(canvas, mx, my);  
			self.cursorIndex = idx;  
		} else if (!pressed(MOUSE_LEFT)) {  
			// ★ 释放时解锁
			if (self.isDragging) ui_dragging = false;
			self.isDragging = false;  
		}
	
		if (self.isFocused) {  
			if (self.blinkSpeed > 0) {  
				self.blinkTimer = (self.blinkTimer + 1) % self.blinkSpeed;  
			} else {  
				self.blinkTimer = 0;  
			}  
	
			int totalChars = vox_text_char_count(self.text);  
			bool shiftHold = pressed(KEY_SHIFT);  
			bool ctrlHold = pressed(KEY_CTRL);  
		
			if (self.allowSelectAll && ctrlHold && keyDown(KEY_A)) {  
				self.selectAll();  
			}  
		
			if (self.allowUndoRedo && ctrlHold && keyDown(KEY_Z)) {  
				self.undo();  
			}  
		
			if (self.allowUndoRedo && ctrlHold && keyDown(KEY_Y)) {  
				self.redo();  
			}  

			// Ctrl + C (复制)
			if (ctrlHold && keyDown(KEY_C)) {
				if (self.hasSelection()) {
				int sStart = self.getSelectionStart();
				int sEnd = self.getSelectionEnd();
				string selText = vox_text_slice(self.text, sStart, sEnd);
				setClipboard(selText);
				}
			}

			// Ctrl + X (剪切)
			if (ctrlHold && keyDown(KEY_X) && !self.isReadOnly) {
				if (self.hasSelection()) {
					int sStart = self.getSelectionStart();
					int sEnd = self.getSelectionEnd();
					if (!self.isRangeReadOnly(sStart, sEnd)) {
						string selText = vox_text_slice(self.text, sStart, sEnd);
						setClipboard(selText);
						self.deleteSelection();
					}
				}
			}

		// Ctrl + V (粘贴)
		if (ctrlHold && keyDown(KEY_V) && !self.isReadOnly) {
			string clipText = getClipboard();
			if (clipText.size() > 0) {
				if (!self.isPosReadOnly(self.cursorIndex)) {
					self.saveStateForUndo();
					if (self.hasSelection()) {
						self.deleteSelection();
					}
					self.text = vox_text_insert(self.text, self.cursorIndex, clipText);
					int addedChars = vox_text_char_count(clipText);
					self.cursorIndex = self.cursorIndex + addedChars;
					self.selectAnchor = self.cursorIndex;
				}
			}
		}
	
		if (keyRepeated(KEY_TAB) && !self.isReadOnly) {  
			string spaces = "";  
			for (int i = 0; i < self.tabSpaces; i++) spaces = spaces + " ";  
			if (self.hasSelection()) self.deleteSelection();  
			if (!self.isPosReadOnly(self.cursorIndex)) {  
				self.saveStateForUndo();  
				self.text = vox_text_insert(self.text, self.cursorIndex, spaces);  
				self.cursorIndex = self.cursorIndex + self.tabSpaces;  
				self.selectAnchor = self.cursorIndex;  
			}  
		}  
	
		if (keyRepeated(KEY_LEFT)) {  
			if (self.cursorIndex > 0) {  
				self.cursorIndex = self.cursorIndex - 1;
				if (!shiftHold) self.selectAnchor = self.cursorIndex;  
			}  
		}  
		if (keyRepeated(KEY_RIGHT)) {  
			if (self.cursorIndex < totalChars) {  
				self.cursorIndex = self.cursorIndex + 1;  
				if (!shiftHold) self.selectAnchor = self.cursorIndex;  
			}  
		}  
	
		if (self.isMultiLine) {  
			int lineCount = vox_text_get_line_count(self.text);  
			int curLine = 0;  
			int curCol = 0;  
			int acc = 0;  
			for (int i = 0; i < lineCount; i++) {  
			int clen = vox_text_char_count(vox_text_get_line(self.text, i));  
			if (self.cursorIndex <= acc + clen) {  
				curLine = i;  
				curCol = self.cursorIndex - acc;  
				break;  
			}  
			acc = acc + clen + 1;  
			}  
	
			if (keyRepeated(KEY_UP)) {  
				if (curLine > 0) {  
					int prevLineLen = vox_text_char_count(vox_text_get_line(self.text, curLine - 1));  
					int targetCol = curCol > prevLineLen ? prevLineLen : curCol;  
					int targetAcc = 0;  
					for (int i = 0; i < curLine - 1; i++) {  
						targetAcc = targetAcc + vox_text_char_count(vox_text_get_line(self.text, i)) + 1;  
					}  
					self.cursorIndex = targetAcc + targetCol;  
					if (!shiftHold) self.selectAnchor = self.cursorIndex;  
				}  
			}  
	
			if (keyRepeated(KEY_DOWN)) {  
				if (curLine < lineCount - 1) {  
					int nextLineLen = vox_text_char_count(vox_text_get_line(self.text, curLine + 1));  
					int targetCol = curCol > nextLineLen ? nextLineLen : curCol;  
					int targetAcc = 0;  
					for (int i = 0; i <= curLine; i++) {  
						targetAcc = targetAcc + vox_text_char_count(vox_text_get_line(self.text, i)) + 1;  
					}  
					self.cursorIndex = targetAcc + targetCol;  
					if (!shiftHold) self.selectAnchor = self.cursorIndex;  
				}  
			}  
		}  
	
		if (keyDown(KEY_HOME)) {  
			int targetPos = 0;  
			if (self.isMultiLine && !ctrlHold) {  
				int lineCount = vox_text_get_line_count(self.text);  
				int acc = 0;  
				for (int i = 0; i < lineCount; i++) {  
					int clen = vox_text_char_count(vox_text_get_line(self.text, i));  
					if (self.cursorIndex <= acc + clen) {  
						targetPos = acc;  
						break;  
					}  
					acc = acc + clen + 1;  
				}  
			}  
			self.cursorIndex = targetPos;  
			if (!shiftHold) self.selectAnchor = targetPos;  
		}  
	
		if (keyDown(KEY_END)) {  
			int targetPos = totalChars;  
			if (self.isMultiLine && !ctrlHold) {  
				int lineCount = vox_text_get_line_count(self.text);  
				int acc = 0;  
				for (int i = 0; i < lineCount; i++) {  
					int clen = vox_text_char_count(vox_text_get_line(self.text, i));  
					if (self.cursorIndex <= acc + clen) {  
						targetPos = acc + clen;  
						break;  
					}  
					acc = acc + clen + 1;  
				}  
			}  
			self.cursorIndex = targetPos;  
			if (!shiftHold) self.selectAnchor = targetPos;  
		}  
	
		string charIn = getCharInput();  
		if (charIn.size() > 0 && !self.isReadOnly) {  
			if (!self.isPosReadOnly(self.cursorIndex)) {  
				self.saveStateForUndo();  
				if (self.hasSelection()) {  
					self.deleteSelection();  
				}  
				self.text = vox_text_insert(self.text, self.cursorIndex, charIn);  
				int addedChars = vox_text_char_count(charIn);  
				self.cursorIndex = self.cursorIndex + addedChars;  
				self.selectAnchor = self.cursorIndex;  
			}  
		}  
	
		if (keyRepeated(KEY_BACKSPACE) && !self.isReadOnly) {  
			if (self.hasSelection()) {  
				self.deleteSelection();  
			} else if (self.cursorIndex > 0) {  
				if (!self.isPosReadOnly(self.cursorIndex - 1)) {  
					self.saveStateForUndo();  
					self.text = vox_text_erase(self.text, self.cursorIndex - 1, self.cursorIndex);  
					self.cursorIndex = self.cursorIndex - 1;  
					self.selectAnchor = self.cursorIndex;  
				}
			}  
		}  
	
		if (keyRepeated(KEY_DELETE) && !self.isReadOnly) {  
			if (self.hasSelection()) {  
				self.deleteSelection();  
			} else if (self.cursorIndex < totalChars) {  
				if (!self.isPosReadOnly(self.cursorIndex)) {  
					self.saveStateForUndo();  
					self.text = vox_text_erase(self.text, self.cursorIndex, self.cursorIndex + 1);  
				}  
			}  
		}  
	
		if (self.isMultiLine && keyRepeated(KEY_ENTER) && !self.isReadOnly) {  
			if (!self.isPosReadOnly(self.cursorIndex)) {  
				self.saveStateForUndo();  
				if (self.hasSelection()) {  
					self.deleteSelection();  
				}  
				self.text = vox_text_insert(self.text, self.cursorIndex, "\n");  
				self.cursorIndex = self.cursorIndex + 1;  
				self.selectAnchor = self.cursorIndex;  
			}  
		}  
		} else {  
			self.blinkTimer = 0;  
		}  
	
		self.draw(canvas);  
	}

	/-
	Draw the box, text, selection highlight and blinking caret.
	Args:
	 - canvas (Window): the window to draw on.

	画出输入框、文字、选中高光和闪烁的光标。
	参数：
	 - canvas (Window)：要绘制的窗口。
	-/
	public void draw(Window canvas) {  
		Color border = self.isFocused ? self.theme.focusBorderColor : self.theme.borderColor;  
		Draw.roundRect(canvas, self.x, self.y, self.w, self.h, self.theme.borderRadius, self.theme.normalBg, true);  
		Draw.roundRect(canvas, self.x, self.y, self.w, self.h, self.theme.borderRadius, border, false, self.isFocused ? 2 : 1);  

		int innerX = self.x + 8;  
		int innerY = self.y + 6;  
		int innerW = self.w - 16;  
		int innerH = self.h - 12;  

		Draw.setClip(canvas, innerX, innerY, innerW, innerH);  

		if (!self.isMultiLine) {  
		string displayTxt = self.text;  
		if (self.isPassword) {  
			string mask = "";  
			for (int i = 0; i < vox_text_char_count(self.text); i++) mask = mask + "*";  
			displayTxt = mask;  
		}  

		string beforeCaret = vox_text_slice(displayTxt, 0, self.cursorIndex);  
		int caretRelX = Draw.measureText(canvas, beforeCaret, self.font);  

		if (caretRelX - self.scrollOffset > innerW - 15) {  
			self.scrollOffset = caretRelX - innerW + 15;  
		} else if (caretRelX - self.scrollOffset < 10) {  
			self.scrollOffset = caretRelX - 10;  
			if (self.scrollOffset < 0) self.scrollOffset = 0;  
		}  

		int renderX = innerX - self.scrollOffset;  

		if (self.hasSelection()) {  
			int sStart = self.getSelectionStart();  
			int sEnd = self.getSelectionEnd();  
			int selX1 = Draw.measureText(canvas, vox_text_slice(displayTxt, 0, sStart), self.font);  
			int selX2 = Draw.measureText(canvas, vox_text_slice(displayTxt, 0, sEnd), self.font);  
			Draw.rect(canvas, renderX + selX1, innerY, selX2 - selX1, self.lineHeight, self.theme.selectionBg, true);  
		}  

		if (displayTxt.size() == 0 && !self.isFocused) {  
			Draw.text(canvas, self.placeholder, innerX, innerY, self.theme.disabledTextColor, self.font);  
		} else {  
			Draw.text(canvas, displayTxt, renderX, innerY, self.theme.textColor, self.font);  
		}  

		int cx = renderX + caretRelX;  
		if (self.isFocused) {  
			vox_set_ime_pos(canvas.getHandle(), cx, innerY + self.lineHeight);  

			bool showCaret = (self.blinkSpeed == 0) || (self.blinkTimer < self.blinkSpeed / 2);  
			if (showCaret) {  
			if (self.cursorImage.getHandle() != 0) {  
				Draw.image(canvas, self.cursorImage, cx, innerY, 0, self.lineHeight);  
			} else if (self.cursorSvg.getHandle() != 0) {  
				Draw.svg(canvas, self.cursorSvg, cx, innerY, 0, self.lineHeight);  
			} else {  
				Draw.line(canvas, cx, innerY + 2, cx, innerY + self.lineHeight - 2, self.cursorColor, self.cursorWidth);  
			}  
			}  
		}  
		} else {  
		int lineCount = vox_text_get_line_count(self.text);  
		int caretLine = 0;  
		int caretCol = 0;  
		int acc = 0;  
		for (int i = 0; i < lineCount; i++) {  
			int curLen = vox_text_char_count(vox_text_get_line(self.text, i));  
			if (self.cursorIndex <= acc + curLen) {  
			caretLine = i;  
			caretCol = self.cursorIndex - acc;  
			break;  
			}  
			acc = acc + curLen + 1;  
		}  

		int caretYRel = caretLine * self.lineHeight;  
		if (caretYRel - self.scrollY > innerH - self.lineHeight) {  
			self.scrollY = caretYRel - innerH + self.lineHeight;  
		} else if (caretYRel - self.scrollY < 0) {  
			self.scrollY = caretYRel;  
		}  

		string curLineText = vox_text_get_line(self.text, caretLine);  
		string beforeCursor = vox_text_slice(curLineText, 0, caretCol);  
		int caretXRel = Draw.measureText(canvas, beforeCursor, self.font);  

		if (caretXRel - self.scrollOffset > innerW - 15) {  
			self.scrollOffset = caretXRel - innerW + 15;  
		} else if (caretXRel - self.scrollOffset < 10) {  
			self.scrollOffset = caretXRel - 10;  
			if (self.scrollOffset < 0) self.scrollOffset = 0;  
		}  

		int renderX = innerX - self.scrollOffset;  
		int renderY = innerY - self.scrollY;  

		if (self.hasSelection()) {  
			int sStart = self.getSelectionStart();  
			int sEnd = self.getSelectionEnd();  
			int lineCharAcc = 0;  
			for (int i = 0; i < lineCount; i++) {  
			string lStr = vox_text_get_line(self.text, i);  
			int lLen = vox_text_char_count(lStr);  
			int lineStartIdx = lineCharAcc;  
			int lineEndIdx = lineCharAcc + lLen;  

			if (sEnd > lineStartIdx && sStart < lineEndIdx) {  
				int fromCol = sStart > lineStartIdx ? sStart - lineStartIdx : 0;  
				int toCol = sEnd < lineEndIdx ? sEnd - lineStartIdx : lLen;  
				int x1 = Draw.measureText(canvas, vox_text_slice(lStr, 0, fromCol), self.font);  
				int x2 = Draw.measureText(canvas, vox_text_slice(lStr, 0, toCol), self.font);  
				Draw.rect(canvas, renderX + x1, renderY + (i * self.lineHeight), x2 - x1, self.lineHeight, self.theme.selectionBg, true);  
			}  
			lineCharAcc = lineEndIdx + 1;  
			}  
		}  

		if (self.text.size() == 0 && !self.isFocused) {  
			Draw.text(canvas, self.placeholder, innerX, innerY, self.theme.disabledTextColor, self.font);  
		} else {  
			int lineY = renderY;  
			for (int i = 0; i < lineCount; i++) {  
			string lineStr = vox_text_get_line(self.text, i);  
			Draw.text(canvas, lineStr, renderX, lineY, self.theme.textColor, self.font);  
			lineY = lineY + self.lineHeight;  
			}  

			if (self.isFocused) {  
			int caretX = renderX + caretXRel;  
			int cy = renderY + (caretLine * self.lineHeight);  

			vox_set_ime_pos(canvas.getHandle(), caretX, cy + self.lineHeight);  

			bool showCaret = (self.blinkSpeed == 0) || (self.blinkTimer < self.blinkSpeed / 2);  
			if (showCaret) {  
				if (self.cursorImage.getHandle() != 0) {  
				Draw.image(canvas, self.cursorImage, caretX, cy, 0, self.lineHeight);  
				} else if (self.cursorSvg.getHandle() != 0) {  
				Draw.svg(canvas, self.cursorSvg, caretX, cy, 0, self.lineHeight);  
				} else {  
				Draw.line(canvas, caretX, cy + 2, caretX, cy + self.lineHeight - 2, self.cursorColor, self.cursorWidth);  
				}  
			}  
			}  
		}  
		}  

		Draw.resetClip(canvas);  
	}  
}

// 3. 复选框类 Checkbox
/-
A small tick box with an optional label that toggles when clicked.

一个小巧的勾选框，可以带文字标签，点击即可切换状态。
-/
class Checkbox {
	public int x, y, size;
	public void setPosition(int x, int y) { self.x = x; self.y = y; }
	public int getX() { return self.x; }
	public int getY() { return self.y; }
	public string label;
	public bool checked;
	public UITheme theme;
	public Font font;

	public void _init_(int x=0, int y=0, string label="", bool isChecked=false) {
		self.x = x;
		self.y = y;
		self.size = 22;
		self.label = label;
		self.checked = isChecked;
		self.theme = defaultUITheme;
		self.font = new Font();
	}

	/-
	Choose the font used for the label.
	Args:
	 - font (Font): the label font.

	设置标签使用的字体。
	参数：
	 - font (Font)：标签字体。
	-/
	public void setFont(Font font) {
		self.font = font;
	}

	/-
	Check whether the box is ticked.
	Returns:
	 - bool: true when checked.

	检查勾选框是否已勾选。
	返回：
	 - bool：已勾选时返回 true。
	-/
	public bool isChecked() {
		return self.checked;
	}

	/-
	Tick or untick the box from code.
	Args:
	 - val (bool): true to tick it, false to clear it.

	用代码勾选或取消勾选。
	参数：
	 - val (bool)：true 勾选，false 取消。
	-/
	public void setChecked(bool val) {
		self.checked = val;
	}

	/-
	Pick the UITheme used for colors.
	Args:
	 - theme (UITheme): the theme to apply.

	选择勾选框使用的配色主题。
	参数：
	 - theme (UITheme)：要应用的主题。
	-/
	public void setTheme(UITheme theme) {
		self.theme = theme;
	}

	/-
	Handle a click on the box or the label, then draw it.
	Args:
	 - canvas (Window): the window being drawn.

	处理点击（点方框或点文字都行），然后把它画出来。
	参数：
	 - canvas (Window)：正在绘制的窗口。
	-/
	public void update(Window canvas) {
		int labelW = Draw.measureText(canvas, self.label, self.font);
		int totalW = self.size + 10 + labelW;
		bool hovered = collision.isCollisionPointRect(mouseX(canvas), mouseY(canvas), self.x, self.y, totalW, self.size);

		if (hovered) {
			setCursor(CURSOR_HAND);
		}

		if (keyDown(MOUSE_LEFT) && hovered) {
			self.checked = !self.checked;
		}
		self.draw(canvas);
	}

	/-
	Draw the box, the tick mark and the label.
	Args:
	 - canvas (Window): the window to draw on.

	画出方框、对勾和标签文字。
	参数：
	 - canvas (Window)：要绘制的窗口。
	-/
	public void draw(Window canvas) {
		Color boxBg = self.checked ? self.theme.activeBg : self.theme.normalBg;
		Draw.roundRect(canvas, self.x, self.y, self.size, self.size, 4, boxBg, true);
		Draw.roundRect(canvas, self.x, self.y, self.size, self.size, 4, self.theme.borderColor, false, 1);

		if (self.checked) {
			Draw.line(canvas, self.x + 4, self.y + 11, self.x + 9, self.y + 16, RGB(255, 255, 255), 2);
			Draw.line(canvas, self.x + 9, self.y + 16, self.x + 18, self.y + 6, RGB(255, 255, 255), 2);
		}

		if (self.label.size() > 0) {
			Draw.text(canvas, self.label, self.x + self.size + 8, self.y - 1, self.theme.textColor, self.font);
		}
	}
}

// 4. 下拉框选择器 Select (Dropdown)
/-
A dropdown that shows one option and opens a list when clicked.

一个下拉选择框：平时显示当前选项，点击后展开列表。
-/
class Select {
	public int x, y, w, h;
	public void setPosition(int x, int y) { self.x = x; self.y = y; }
	public int getX() { return self.x; }
	public int getY() { return self.y; }
	public List<string> options;
	public int selectedIndex;
	public bool isOpen;
	public UITheme theme;
	public Font font;

	public void _init_(int x=0, int y=0, int width=160, int height=40) {
		self.x = x;
		self.y = y;
		self.w = width;
		self.h = height;
		self.selectedIndex = 0;
		self.isOpen = false;
		self.theme = defaultUITheme;
		self.font = new Font();
	}

	/-
	Choose the font used for the options.
	Args:
	 - font (Font): the option font.

	设置选项文字使用的字体。
	参数：
	 - font (Font)：选项字体。
	-/
	public void setFont(Font font) {
		self.font = font;
	}

	/-
	Pick the UITheme used for colors.
	Args:
	 - theme (UITheme): the theme to apply.

	选择下拉框使用的配色主题。
	参数：
	 - theme (UITheme)：要应用的主题。
	-/
	public void setTheme(UITheme theme) {
		self.theme = theme;
	}

	/-
	Add one option to the end of the list.
	Args:
	 - option (string): the text to show.

	在列表末尾添加一个选项。
	参数：
	 - option (string)：要显示的文字。
	-/
	public void addOption(string option) {
		self.options.add(option);
	}

	/-
	Get the text of the current option.
	Returns:
	 - string: the selected text, or an empty string when there is no valid choice.

	获取当前选项的文字。
	返回：
	 - string：选中项文字；没有有效选项时返回空字符串。
	-/
	public string getSelected() {
		if (self.options.size() == 0 || self.selectedIndex < 0 || self.selectedIndex >= self.options.size()) {
			return "";
		}
		return self.options[self.selectedIndex];
	}

	/-
	Handle opening, choosing and closing the dropdown, then draw it.
	Args:
	 - canvas (Window): the window being drawn.

	处理下拉框的展开、选择和收起，然后把它画出来。
	参数：
	 - canvas (Window)：正在绘制的窗口。
	-/
	public void update(Window canvas) {
		int mx = mouseX(canvas);
		int my = mouseY(canvas);
		bool mainHovered = collision.isCollisionPointRect(mx, my, self.x, self.y, self.w, self.h);

		if (mainHovered) {
			setCursor(CURSOR_HAND);
		}

		if (keyDown(MOUSE_LEFT)) {
			if (mainHovered) {
				self.isOpen = !self.isOpen;
			} else if (self.isOpen) {
				int menuH = self.options.size() * self.h;
				if (collision.isCollisionPointRect(mx, my, self.x, self.y + self.h, self.w, menuH)) {
					int clickedIdx = (my - (self.y + self.h)) / self.h;
					if (clickedIdx >= 0 && clickedIdx < self.options.size()) {
						self.selectedIndex = clickedIdx;
					}
				}
				self.isOpen = false;
			}
		}

		self.draw(canvas);
	}

	/-
	Draw the closed box and, when open, the option list.
	Args:
	 - canvas (Window): the window to draw on.

	画出收起状态的框；展开时还会画出选项列表。
	参数：
	 - canvas (Window)：要绘制的窗口。
	-/
	public void draw(Window canvas) {
		Draw.roundRect(canvas, self.x, self.y, self.w, self.h, self.theme.borderRadius, self.theme.normalBg, true);
		Draw.roundRect(canvas, self.x, self.y, self.w, self.h, self.theme.borderRadius, self.theme.borderColor, false, 1);

		string curText = self.getSelected();
		if (curText.size() > 0) {
			Draw.text(canvas, curText, self.x + 8, self.y + 8, self.theme.textColor, self.font);
		}

		int arrowX = self.x + self.w - 18;
		int arrowY = self.y + 16;
		Draw.line(canvas, arrowX, arrowY, arrowX + 4, arrowY + 5, self.theme.textColor, 2);
		Draw.line(canvas, arrowX + 4, arrowY + 5, arrowX + 8, arrowY, self.theme.textColor, 2);

		if (self.isOpen) {
			for (int i = 0; i < self.options.size(); i++) {
				int itemY = self.y + self.h + (i * self.h);
				bool isHover = collision.isCollisionPointRect(mouseX(canvas), mouseY(canvas), self.x, itemY, self.w, self.h);
				if (isHover) setCursor(CURSOR_HAND);

				Color itemBg = isHover ? self.theme.hoverBg : self.theme.normalBg;
				Draw.rect(canvas, self.x, itemY, self.w, self.h, itemBg, true);
				Draw.rect(canvas, self.x, itemY, self.w, self.h, self.theme.borderColor, false, 1);
				Draw.text(canvas, self.options[i], self.x + 8, itemY + 8, self.theme.textColor, self.font);
			}
		}
	}
}

// 5. 高级文本标签 Label
/-
A line of text with alignment, font size and automatic ellipsis for long content ✨

一行可对齐、可调字号的文字，太长时会自动加上省略号。
-/
class Label {
	public int x, y, w, h;
	public void setPosition(int x, int y) { self.x = x; self.y = y; }
	public int getX() { return self.x; }
	public int getY() { return self.y; }
	public void update(Window canvas) {}
	public string text;
	public int fontSize;
	public Color color;
	public int textAlign;     // 0=左对齐, 1=居中, 2=右对齐
	public int maxLines;      
	public bool visible;      
	public UITheme theme;
	public string accessibilityLabel;
	public string id;
	public Font font;

	public void _init_(int x=0, int y=0, int width=200, int height=24, string text="") {
		self.x = x;
		self.y = y;
		self.w = width;
		self.h = height;
		self.text = text;
		self.fontSize = 16;
		self.color = RGB(255, 255, 255);
		self.textAlign = 0;
		self.maxLines = 1;
		self.visible = true;
		self.theme = defaultUITheme;
		self.accessibilityLabel = "";
		self.id = "";
		self.font = new Font("Microsoft YaHei", self.fontSize);
	}

	// ★ 别名
	/-
	An alias for setFontSize, kept for convenience.
	Args:
	 - size (int): the new font size.

	setFontSize 的别名，叫起来更顺手。
	参数：
	 - size (int)：新的字号。
	-/
	public void setTextSize(int size) {
		self.setFontSize(size);
	}

	/-
	Set the text size and rebuild the font to match.
	Args:
	 - size (int): the new font size in pixels.

	设置文字大小，并按照字号重新创建字体。
	参数：
	 - size (int)：新的字号（像素）。
	-/
	public void setFontSize(int size) {
		self.fontSize = size;
		self.font = new Font("Microsoft YaHei", size);
	}

	/-
	Replace the label text.
	Args:
	 - val (string): the new text.

	替换标签文字。
	参数：
	 - val (string)：新的文字。
	-/
	public void setText(string val) {
		self.text = val;
	}

	/-
	Draw the text, shortening it with dots when maxLines is one and it is too wide.
	Args:
	 - canvas (Window): the window to draw on.

	画出文字；当 maxLines 为 1 且文字太宽时，会用省略号截短。
	参数：
	 - canvas (Window)：要绘制的窗口。
	-/
	public void draw(Window canvas) {
		if (!self.visible) return;

		string renderTxt = self.text;
		int textW = Draw.measureText(canvas, renderTxt, self.font);

		if (self.maxLines == 1 && self.w > 0 && textW > self.w) {
			for (int i = vox_text_char_count(renderTxt) - 1; i > 0; i = i - 1) {
				string testStr = vox_text_slice(renderTxt, 0, i) + "...";
				if (Draw.measureText(canvas, testStr, self.font) <= self.w) {
					renderTxt = testStr;
					break;
				}
			}
			textW = Draw.measureText(canvas, renderTxt, self.font);
		}

		int tx = self.x;
		if (self.w > 0) {
			if (self.textAlign == 1) {
				tx = self.x + (self.w - textW) / 2;
			} else if (self.textAlign == 2) {
				tx = self.x + self.w - textW;
			}
		}

		Draw.text(canvas, renderTxt, tx, self.y, self.color, self.font);
	}
}

// 6. 颜色选择器 ColorPicker
/-
A color picker with preset swatches and a hue and saturation area. It can sit inline or open its own window.

一个颜色选择器，带预设色块和色相、饱和度区域，可以内联显示，也可以弹出独立窗口 🎨
-/
class ColorPicker {
	public int x, y, w, h;
	public void setPosition(int x, int y) { self.x = x; self.y = y; }
	public int getX() { return self.x; }
	public int getY() { return self.y; }
	public bool onlyWindow; 
	
	public Color selectedColor;
	public UITheme theme;
	public Font font;
	
	public List<Color> presetColors;
	public int cols;
	public int cellSize;
	public int padding;

	private int r, g, b;
	private int curH, curS, curV; 
	
	private bool isDraggingPalette;
	private bool isDraggingValue;
	
	private Input inputHex;
	private Input inputR;
	private Input inputG;
	private Input inputB;
	
	public void _init_(int x=0, int y=0, int width=260, bool onlyWindow=false) {
		self.x = x; self.y = y; self.w = width;
		self.onlyWindow = onlyWindow; 
		self.cols = 8; self.padding = 4;
		self.cellSize = (self.w - self.padding * (self.cols + 1)) / self.cols;
		self.selectedColor = window.RGB(255, 255, 255);
		self.theme = defaultUITheme;
		self.font = new Font("Microsoft YaHei", 14);
		
		self.presetColors = [];
		self.presetColors.add(window.RGB(255, 0, 0));   self.presetColors.add(window.RGB(255, 128, 0));
		self.presetColors.add(window.RGB(255, 255, 0)); self.presetColors.add(window.RGB(0, 255, 0));
		self.presetColors.add(window.RGB(0, 255, 255)); self.presetColors.add(window.RGB(0, 0, 255));
		self.presetColors.add(window.RGB(128, 0, 128)); self.presetColors.add(window.RGB(255, 255, 255));
		self.presetColors.add(window.RGB(0, 0, 0));     self.presetColors.add(window.RGB(128, 128, 128));
		
		int rows = (self.presetColors.size() + self.cols - 1) / self.cols;
		int presetH = rows * (self.cellSize + self.padding) + self.padding;
		
		if (self.onlyWindow) {
			self.h = 40; 
		} else {
			self.h = presetH + (self.w - self.padding * 2) + 15; 
		}

		self.r = 255; self.g = 255; self.b = 255;
		self.curH = 0; self.curS = 0; self.curV = 100;
		self.isDraggingPalette = false;
		self.isDraggingValue = false;

		self.inputHex = new Input(0, 0, 120, 30);  // ★ HEX 框变宽
		self.inputR = new Input(0, 0, 65, 30);     // ★ RGB 框变宽
		self.inputG = new Input(0, 0, 65, 30);
		self.inputB = new Input(0, 0, 65, 30);
		self.inputHex.setFont(self.font);
		self.inputR.setFont(self.font);
		self.inputG.setFont(self.font);
		self.inputB.setFont(self.font);
	}

	/-
	Get the color the user has chosen.
	Returns:
	 - Color: the current color.

	获取用户当前选中的颜色。
	返回：
	 - Color：当前颜色。
	-/
	public Color getColor() { return self.selectedColor; }

	/-
	Pick the UITheme used for the picker.
	Args:
	 - theme (UITheme): the theme to apply.

	选择颜色选择器使用的主题。
	参数：
	 - theme (UITheme)：要应用的主题。
	-/
	public void setTheme(UITheme theme) { self.theme = theme; }

	/-
	Handle mouse input and draw the picker. In window mode, a click opens the big picker.
	Args:
	 - canvas (Window): the window being drawn.

	处理鼠标输入并绘制选择器。窗口模式下，点击会打开大号取色窗口。
	参数：
	 - canvas (Window)：正在绘制的窗口。
	-/
	public void update(Window canvas) {
		bool hovered = collision.isCollisionPointRect(mouseX(canvas), mouseY(canvas), self.x, self.y, self.w, self.h);

		if (self.onlyWindow) {
			if (hovered) setCursor(CURSOR_HAND);
			if (hovered && keyDown(MOUSE_LEFT) && !ui_dragging) {
				self.openAdvancedWindow();
			}
			self.draw(canvas);
		} else {
			self.updateInline(canvas);
			self.drawInline(canvas);
		}
	}

	/-
	Draw the compact preview swatch used by window mode.
	Args:
	 - canvas (Window): the window to draw on.

	画出窗口模式下那个小巧的颜色预览块。
	参数：
	 - canvas (Window)：要绘制的窗口。
	-/
	public void draw(Window canvas) {
		Draw.roundRect(canvas, self.x, self.y, self.w, self.h, self.theme.borderRadius, self.theme.normalBg, true);
		Draw.roundRect(canvas, self.x, self.y, self.w, self.h, self.theme.borderRadius, self.theme.borderColor, false, 1);
		
		int sqSize = self.h - 10;
		Draw.roundRect(canvas, self.x + 5, self.y + 5, sqSize, sqSize, 4, self.selectedColor, true);
		Draw.roundRect(canvas, self.x + 5, self.y + 5, sqSize, sqSize, 4, window.RGB(0,0,0), false, 1);
		
		Draw.text(canvas, "点击选择颜色...", self.x + sqSize + 15, self.y + 10, self.theme.textColor, self.font);
	}

	// ------------------- 内联模式 -------------------
	private void updateInline(Window canvas) {
		int mx = mouseX(canvas);
		int my = mouseY(canvas);
		int presetH = ((self.presetColors.size() + self.cols - 1) / self.cols) * (self.cellSize + self.padding) + self.padding;
		
		if (mx >= self.x && mx <= self.x + self.w && my >= self.y && my < self.y + presetH) {
			if (keyDown(MOUSE_LEFT) && !ui_dragging) {
				int col = (mx - self.x - self.padding) / (self.cellSize + self.padding);
				int row = (my - self.y - self.padding) / (self.cellSize + self.padding);
				int idx = row * self.cols + col;
				if (idx >= 0 && idx < self.presetColors.size()) {
					self.selectedColor = self.presetColors[idx];
					self.rgbToHsv(self.selectedColor.r, self.selectedColor.g, self.selectedColor.b);
				}
			}
		}

		int px = self.x + self.padding;
		int py = self.y + presetH + 10;
		int pw = self.w - self.padding * 2;
		int ph = pw;

		if (collision.isCollisionPointRect(mx, my, px, py, pw, ph) && keyDown(MOUSE_LEFT) && !ui_dragging) {
			ui_dragging = true; 
			self.isDraggingPalette = true;
		}
		
		if (self.isDraggingPalette && pressed(MOUSE_LEFT)) {
			int rx = mx - px; if (rx < 0) rx = 0; if (rx > pw) rx = pw;
			int ry = my - py; if (ry < 0) ry = 0; if (ry > ph) ry = ph;
			self.curH = (rx * 360) / pw;
			self.curS = 100 - ((ry * 100) / ph);
			self.selectedColor = self.hsvToRgb(self.curH, self.curS, self.curV);
		}
		if (!pressed(MOUSE_LEFT)) {
			if (self.isDraggingPalette) ui_dragging = false;
			self.isDraggingPalette = false;
		}
	}

	private void drawInline(Window canvas) {
		int presetH = ((self.presetColors.size() + self.cols - 1) / self.cols) * (self.cellSize + self.padding) + self.padding;
		
		for (int i = 0; i < self.presetColors.size(); i++) {
			int col = i % self.cols;
			int row = i / self.cols;
			int cx = self.x + self.padding + col * (self.cellSize + self.padding);
			int cy = self.y + self.padding + row * (self.cellSize + self.padding);
			Color c = self.presetColors[i];
			Draw.roundRect(canvas, cx, cy, self.cellSize, self.cellSize, 4, c, true);
			if (c.r == self.selectedColor.r && c.g == self.selectedColor.g && c.b == self.selectedColor.b) {
				Draw.roundRect(canvas, cx - 2, cy - 2, self.cellSize + 4, self.cellSize + 4, 5, self.theme.focusBorderColor, false, 2);
			} else {
				Draw.roundRect(canvas, cx, cy, self.cellSize, self.cellSize, 4, window.RGB(0, 0, 0), false, 1);
			}
		}

		int px = self.x + self.padding;
		int py = self.y + presetH + 10;
		int pw = self.w - self.padding * 2;
		int ph = pw;
		
		int64 hsvHandle = vox_image_create_hsv_palette(pw, ph);
		vox_draw_image(canvas.getHandle(), hsvHandle, px, py, pw, ph);
		vox_image_destroy_handle(hsvHandle);
		
		int cursorX = px + (self.curH * pw) / 360;
		int cursorY = py + ((100 - self.curS) * ph) / 100;
		Draw.circle(canvas, cursorX, cursorY, 5, window.RGB(255, 255, 255), false, 2);
		Draw.circle(canvas, cursorX, cursorY, 6, window.RGB(0, 0, 0), false, 1);
	}

	// ------------------- 独立窗口模式 -------------------
	private void openAdvancedWindow() {
		Window pickerWin = window.Window(540, 380, "颜色拾取器");
		
		bool finished = false;
		Color originalColor = self.selectedColor; // ★ 记录原始颜色，用于取消时恢复
		
		self.rgbToHsv(self.selectedColor.r, self.selectedColor.g, self.selectedColor.b);
		self.syncInputsFromColor();
		
		// ★ 调整布局：Y 轴下移
		self.inputHex.x = 20; self.inputHex.y = 90; self.inputHex.w = 120; self.inputHex.h = 30;
		self.inputR.x = 20; self.inputR.y = 150; self.inputR.w = 65; self.inputR.h = 30;
		self.inputG.x = 95; self.inputG.y = 150; self.inputG.w = 65; self.inputG.h = 30;
		self.inputB.x = 170; self.inputB.y = 150; self.inputB.w = 65; self.inputB.h = 30;
		
		int64 hsvHandle = vox_image_create_hsv_palette(200, 200);
		int64 valHandle = 0;
		bool updateValueBar = true;
		int lastH = -1;
		int lastS = -1;

		while (!finished) {
            if (vox_pump_os_messages()) {     // ★ 泵事件 + 刷新鼠标键盘 + 关窗检测
                finished = true;
                break;
            }
            int mx = mouseX(pickerWin), my = mouseY(pickerWin);
			
			if (updateValueBar || self.curH != lastH || self.curS != lastS) {
				if (valHandle != 0) vox_image_destroy_handle(valHandle);
				Color baseColor = self.hsvToRgb(self.curH, self.curS, 100);
				valHandle = vox_image_create_value_bar(30, 200, baseColor.r, baseColor.g, baseColor.b);
				lastH = self.curH; lastS = self.curS;
				updateValueBar = false;
			}

			pickerWin.fill(window.RGB(30, 30, 30));

			// 快捷色块
			int leftX = 20;
			int leftY = 20;
			for (int i = 0; i < self.presetColors.size(); i++) {
				int col = i % self.cols;
				int row = i / self.cols;
				int cx = leftX + col * (self.cellSize + self.padding);
				int cy = leftY + row * (self.cellSize + self.padding);
				Color c = self.presetColors[i];
				Draw.roundRect(pickerWin, cx, cy, self.cellSize, self.cellSize, 4, c, true);
				if (c.r == self.selectedColor.r && c.g == self.selectedColor.g && c.b == self.selectedColor.b) {
					Draw.roundRect(pickerWin, cx - 2, cy - 2, self.cellSize + 4, self.cellSize + 4, 5, self.theme.focusBorderColor, false, 2);
				} else {
					Draw.roundRect(pickerWin, cx, cy, self.cellSize, self.cellSize, 4, window.RGB(0, 0, 0), false, 1);
				}
			}
			
			if (keyDown(MOUSE_LEFT) && !ui_dragging) {
				for (int i = 0; i < self.presetColors.size(); i++) {
					int cx = leftX + (i % self.cols) * (self.cellSize + self.padding);
					int cy = leftY + (i / self.cols) * (self.cellSize + self.padding);
					if (collision.isCollisionPointRect(mx, my, cx, cy, self.cellSize, self.cellSize)) {
						self.selectedColor = self.presetColors[i];
						self.rgbToHsv(self.selectedColor.r, self.selectedColor.g, self.selectedColor.b);
						self.syncInputsFromColor();
						updateValueBar = true;
					}
				}
			}

			// ★ 文本标签往下移
			Draw.text(pickerWin, "HEX:", 20, 70, window.RGB(255, 255, 255), self.font);
			self.inputHex.update(pickerWin);
			
			Draw.text(pickerWin, "RGB:", 20, 130, window.RGB(255, 255, 255), self.font);
			self.inputR.update(pickerWin);
			self.inputG.update(pickerWin);
			self.inputB.update(pickerWin);

			// 处理 Enter
			if (keyDown(KEY_ENTER)) {
				if (self.inputHex.isFocused) {
					string hexStr = self.inputHex.getText();
					if (hexStr.size() > 0 && hexStr.charAt(0) != '#') hexStr = "#" + hexStr;
					if (hexStr.size() == 4) { 
						hexStr = "#" + hexStr.charAt(1) + hexStr.charAt(1) + hexStr.charAt(2) + hexStr.charAt(2) + hexStr.charAt(3) + hexStr.charAt(3);
					}
					
					if (hexStr.size() == 7) {
						int hr = self.hexToInt(hexStr, 1);
						int hg = self.hexToInt(hexStr, 3);
						int hb = self.hexToInt(hexStr, 5);
						if (hr >= 0 && hg >= 0 && hb >= 0) {
							self.selectedColor = window.RGB(hr, hg, hb);
							self.rgbToHsv(hr, hg, hb);
							self.syncInputsFromColor();
							updateValueBar = true;
						}
					}
					self.inputHex.isFocused = false;
				} 
				else if (self.inputR.isFocused || self.inputG.isFocused || self.inputB.isFocused) {
					int nr = self.parseInt(self.inputR.getText(), self.r);
					int ng = self.parseInt(self.inputG.getText(), self.g);
					int nb = self.parseInt(self.inputB.getText(), self.b);
					
					if (nr < 0) nr = 0; if (nr > 255) nr = 255;
					if (ng < 0) ng = 0; if (ng > 255) ng = 255;
					if (nb < 0) nb = 0; if (nb > 255) nb = 255;
					
					self.selectedColor = window.RGB(nr, ng, nb);
					self.rgbToHsv(nr, ng, nb);
					self.syncInputsFromColor();
					updateValueBar = true;
					
					self.inputR.isFocused = false;
					self.inputG.isFocused = false;
					self.inputB.isFocused = false;
				}
			}

			// 色板
			int px = 260;
			int py = 20;
			int pw = 200;
			int ph = 200;
			vox_draw_image(pickerWin.getHandle(), hsvHandle, px, py, pw, ph);
			
			int cursorX = px + (self.curH * pw) / 360;
			int cursorY = py + ((100 - self.curS) * ph) / 100;
			Draw.circle(pickerWin, cursorX, cursorY, 5, window.RGB(255, 255, 255), false, 2);
			Draw.circle(pickerWin, cursorX, cursorY, 6, window.RGB(0, 0, 0), false, 1);

			int vx = 480;
			int vy = 20;
			int vw = 30;
			int vh = 200;
			vox_draw_image(pickerWin.getHandle(), valHandle, vx, vy, vw, vh);
			
			int vCursorY = vy + ((100 - self.curV) * vh) / 100;
			Draw.rect(pickerWin, vx - 2, vCursorY - 1, vw + 4, 3, window.RGB(255, 255, 255), true);
			Draw.rect(pickerWin, vx - 2, vCursorY - 2, vw + 4, 5, window.RGB(0, 0, 0), false, 1);

			if (keyDown(MOUSE_LEFT) && !ui_dragging && !self.inputHex.isFocused && !self.inputR.isFocused && !self.inputG.isFocused && !self.inputB.isFocused) {
				if (collision.isCollisionPointRect(mx, my, px, py, pw, ph)) { ui_dragging = true; self.isDraggingPalette = true; }
				if (collision.isCollisionPointRect(mx, my, vx, vy, vw, vh)) { ui_dragging = true; self.isDraggingValue = true; }
			}
			
			if (pressed(MOUSE_LEFT)) {
				if (self.isDraggingPalette) {
					int rx = mx - px; if (rx < 0) rx = 0; if (rx > pw) rx = pw;
					int ry = my - py; if (ry < 0) ry = 0; if (ry > ph) ry = ph;
					self.curH = (rx * 360) / pw;
					self.curS = 100 - ((ry * 100) / ph);
					self.selectedColor = self.hsvToRgb(self.curH, self.curS, self.curV);
					self.syncInputsFromColor();
				}
				if (self.isDraggingValue) {
					int ry = my - vy; if (ry < 0) ry = 0; if (ry > vh) ry = vh;
					self.curV = 100 - ((ry * 100) / vh);
					self.selectedColor = self.hsvToRgb(self.curH, self.curS, self.curV);
					self.syncInputsFromColor();
				}
			}
			
			if (!pressed(MOUSE_LEFT)) {
				if (self.isDraggingPalette || self.isDraggingValue) ui_dragging = false;
				self.isDraggingPalette = false;
				self.isDraggingValue = false;
			}

			Color preview = self.hsvToRgb(self.curH, self.curS, self.curV);
			Draw.rect(pickerWin, 260, 270, 100, 40, preview, true);
			Draw.rect(pickerWin, 260, 270, 100, 40, window.RGB(0, 0, 0), false, 1);

			int btnY = 320;
			// ★ 按钮整体往左移
			bool hoverOk = collision.isCollisionPointRect(mx, my, 420, btnY, 100, 40);
			bool hoverCancel = collision.isCollisionPointRect(mx, my, 300, btnY, 100, 40);
			if (hoverOk || hoverCancel) setCursor(CURSOR_HAND);

			if (keyDown(MOUSE_LEFT) && !ui_dragging) {
				if (hoverOk) {
					self.selectedColor = preview;
					self.r = preview.r; self.g = preview.g; self.b = preview.b;
					finished = true;
				}
				if (hoverCancel) {
					// ★ 恢复初始颜色
					self.selectedColor = originalColor;
					self.r = originalColor.r; self.g = originalColor.g; self.b = originalColor.b;
					self.rgbToHsv(self.r, self.g, self.b);
					finished = true;
				}
			}
			// ★ 绘制按钮文字和背景框往左移
			Draw.roundRect(pickerWin, 420, btnY, 100, 40, 6, hoverOk ? self.theme.activeBg : self.theme.normalBg, true);
			Draw.text(pickerWin, "确定", 450, btnY + 10, window.RGB(255, 255, 255), self.font);
			
			Draw.roundRect(pickerWin, 300, btnY, 100, 40, 6, hoverCancel ? self.theme.hoverBg : self.theme.normalBg, true);
			Draw.text(pickerWin, "取消", 330, btnY + 10, window.RGB(255, 255, 255), self.font);

			pickerWin.update();
			sleep(16);
		}

		vox_image_destroy_handle(hsvHandle);
        if (valHandle != 0) vox_image_destroy_handle(valHandle);

        // ★ 无论怎么退出，都把拖拽状态复位，否则主界面会永久失活
        ui_dragging = false;
        self.isDraggingPalette = false;
        self.isDraggingValue = false;
        self.inputHex.isFocused = false;
        self.inputR.isFocused = false;
        self.inputG.isFocused = false;
        self.inputB.isFocused = false;
        
        pickerWin.quit();
    }

	// ==================== 辅助函数 ====================
	private void syncInputsFromColor() {
		self.r = self.selectedColor.r; self.g = self.selectedColor.g; self.b = self.selectedColor.b;
		self.inputHex.setText("#" + self.toHex(self.r) + self.toHex(self.g) + self.toHex(self.b));
		self.inputR.setText((string)self.r);
		self.inputG.setText((string)self.g);
		self.inputB.setText((string)self.b);
	}
	
	private int parseInt(string s, int def) {
		if (s.size() == 0) return def;
		int res = 0;
		bool isNeg = false;
		int start = 0;
		if (s.charAt(0) == '-') {
			isNeg = true;
			start = 1;
		}
		for (int i = start; i < s.size(); i++) {
			char c = s.charAt(i);
			if (c >= '0' && c <= '9') res = res * 10 + (c - '0');
			else return def;
		}
		if (isNeg) res = -res;
		return res;
	}
	
	private int hexToInt(string s, int start) {
		if (s.size() < start + 2) return -1;
		return self.hexChar(s.charAt(start)) * 16 + self.hexChar(s.charAt(start + 1));
	}
	
	private int hexChar(char c) {
		int val = (int)c;
		if (val >= 48 && val <= 57) return val - 48;
		if (val >= 97 && val <= 102) return val - 87;
		if (val >= 65 && val <= 70) return val - 55;
		return 0;
	}
	
	private string toHex(int v) {
		string chars = "0123456789ABCDEF";
		if (v < 0) v = 0; if (v > 255) v = 255;
		return chars[v / 16] + chars[v % 16];
	}
	
	private void rgbToHsv(int ir, int ig, int ib) {
		double r = ir / 255.0, g = ig / 255.0, b = ib / 255.0;
		double max = r; if (g > max) max = g; if (b > max) max = b;
		double min = r; if (g < min) min = g; if (b < min) min = b;
		double d = max - min;
		self.curV = (int)(max * 100);
		if (max == 0) { self.curS = 0; self.curH = 0; return; }
		self.curS = (int)((d / max) * 100);
		if (d == 0) { self.curH = 0; return; }
		double h;
		if (max == r) h = (g - b) / d + (g < b ? 6 : 0);
		else if (max == g) h = (b - r) / d + 2;
		else h = (r - g) / d + 4;
		self.curH = (int)(h * 60);
	}
	
	private Color hsvToRgb(int h, int s, int v) {
		double dS = s / 100.0, dV = v / 100.0, c = dV * dS;
		double hp = h / 60.0;
		double rem = hp - (int)(hp / 2.0) * 2.0; 
		double absv = rem - 1.0; if (absv < 0.0) absv = -absv;
		double x = c * (1.0 - absv);
		double m = dV - c;
		double r = 0, g = 0, b = 0;
		if (h < 60)       { r = c; g = x; b = 0; }
		else if (h < 120) { r = x; g = c; b = 0; }
		else if (h < 180) { r = 0; g = c; b = x; }
		else if (h < 240) { r = 0; g = x; b = c; }
		else if (h < 300) { r = x; g = 0; b = c; }
		else              { r = c; g = 0; b = x; }
		return window.RGB((int)((r + m) * 255), (int)((g + m) * 255), (int)((b + m) * 255));
	}
}

// 7. 弹出对话框 MessageBox
/-
A modal panel that dims the window and waits for the user to pick a button.

一个模态对话框：会让窗口变暗，然后等你点一个按钮。
-/
class MessageBox {
    // ★ 核心底层绘制逻辑（私有化）
    private static string show(Window canvas, string title, string msgText, List<string> buttons, UITheme theme, int posX=-1, int posY=-1) {
        bool finished = false;
        string result = "";
        Font titleFont = new Font("Microsoft YaHei", 22);
        Font msgFont = new Font("Microsoft YaHei", 16);

        int winW = canvas.getWidth();
        int winH = canvas.getHeight();
        int boxW = 400;
        int boxH = 160 + buttons.size() * 45;
        int boxX = (posX < 0) ? (winW - boxW) / 2 : posX; // ★ 使用传入的坐标
        int boxY = (posY < 0) ? (winH - boxH) / 2 : posY;
        
        // 如果坐标传入后，会导致弹窗超出屏幕，可以自动修正
        if (boxX < 0) boxX = 0;
        if (boxY < 0) boxY = 0;
        if (boxX + boxW > winW) boxX = winW - boxW;
        if (boxY + boxH > winH) boxY = winH - boxH;

        bool waitForRelease = pressed(MOUSE_LEFT);

        while (!finished) {
            if (vox_pump_os_messages()) {
				finished = true;
				break;
			}
            
            // 遮罩层
            Draw.rect(canvas, 0, 0, winW, winH, RGBA(0, 0, 0, 160), true);

            // 弹窗主面板
            Draw.roundRect(canvas, boxX, boxY, boxW, boxH, theme.borderRadius, theme.normalBg, true);
            // 边框使用当前主题的焦点色（如 error 是红色，succeed 是绿色）
            Draw.roundRect(canvas, boxX, boxY, boxW, boxH, theme.borderRadius, theme.focusBorderColor, false, 2);

            // 绘制文本
            Draw.text(canvas, title, boxX + 20, boxY + 20, theme.textColor, titleFont);
            Draw.text(canvas, msgText, boxX + 20, boxY + 60, theme.textColor, msgFont);

            // 绘制按钮
            int btnY = boxY + 100;
            for (int i = 0; i < buttons.size(); i++) {
                int btnX = boxX + 20;
                int btnW = boxW - 40;
                int btnH = 36;
                
                bool hovered = collision.isCollisionPointRect(mouseX(canvas), mouseY(canvas), btnX, btnY, btnW, btnH);
                if (hovered) setCursor(CURSOR_HAND);

                Color btnBg = hovered ? theme.activeBg : theme.normalBg;
                Draw.roundRect(canvas, btnX, btnY, btnW, btnH, 4, btnBg, true);
                Draw.text(canvas, buttons[i], btnX + 10, btnY + 8, theme.textColor, msgFont);

                if (!waitForRelease && hovered && keyDown(MOUSE_LEFT)) {
                    result = buttons[i];
                    finished = true;
                }
                btnY = btnY + 45;
            }

            canvas.update();
            sleep(16);
            if (!pressed(MOUSE_LEFT)) waitForRelease = false;
        }
        window.message(QUIT); 
		// 吃掉弹框期间残留的边沿状态，防止关窗瞬间误触发主界面
        vox_pump_os_messages();
        return result;
    }

    // 1. 普通信息 (蓝色)
    /-
    Show a blue info dialog and wait for a choice.
    Args:
     - canvas (Window): the window to draw over.
     - title (string): the heading text.
     - msgText (string): the message body.
     - buttons (List<string>): the button labels.
     - customTheme (UITheme): optional colors; null uses the blue default.
     - posX (int): optional left position; -1 centers it.
     - posY (int): optional top position; -1 centers it.
    Returns:
     - string: the label of the clicked button, or an empty string if the window was closed.

    弹出一个蓝色的信息对话框，并等待用户选择。
    参数：
     - canvas (Window)：要覆盖绘制的窗口。
     - title (string)：标题文字。
     - msgText (string)：消息正文。
     - buttons (List<string>)：按钮文字列表。
     - customTheme (UITheme)：可选配色；传 null 用默认蓝色。
     - posX (int)：可选左边距；-1 表示居中。
     - posY (int)：可选上边距；-1 表示居中。
    返回：
     - string：被点击按钮的文字；窗口被关闭时返回空字符串。
    -/
    public static string info(Window canvas, string title, string msgText, List<string> buttons, UITheme customTheme=null, int posX=-1, int posY=-1) {
        UITheme t = customTheme;
		if (!t) {
			t = new UITheme();
			t.focusBorderColor = RGB(0, 122, 204);
			t.activeBg = RGB(0, 122, 204);
		}
        return MessageBox.show(canvas, title, msgText, buttons, t, posX, posY);
    }

    // 2. 错误提示 (红色)
    /-
    Show a red error dialog. Arguments are the same as info().
    Returns:
     - string: the label of the clicked button, or an empty string if the window was closed.

    弹出一个红色的错误对话框，参数和 info() 相同。
    返回：
     - string：被点击按钮的文字；窗口被关闭时返回空字符串。
    -/
    public static string error(Window canvas, string title, string msgText, List<string> buttons, UITheme customTheme=null, int posX=-1, int posY=-1) {
        UITheme t = customTheme;
		if (!t) {
			t.focusBorderColor = RGB(220, 53, 69);
			t.activeBg = RGB(220, 53, 69);
		}
        return MessageBox.show(canvas, title, msgText, buttons, t, posX, posY);
    }

    // 3. 警告提示 (橙色，文字用黑色增强对比度)
    /-
    Show an orange warning dialog. Arguments are the same as info().
    Returns:
     - string: the label of the clicked button, or an empty string if the window was closed.

    弹出一个橙色的警告对话框，参数和 info() 相同。
    返回：
     - string：被点击按钮的文字；窗口被关闭时返回空字符串。
    -/
    public static string warning(Window canvas, string title, string msgText, List<string> buttons, UITheme customTheme=null, int posX=-1, int posY=-1) {
        UITheme t = customTheme;
        if (!t) {
			t.focusBorderColor = RGB(255, 193, 7);
        	t.activeBg = RGB(255, 193, 7);
		}
        return MessageBox.show(canvas, title, msgText, buttons, t, posX, posY);
    }

    // 4. 成功提示 (绿色)
    /-
    Show a green success dialog. Arguments are the same as info().
    Returns:
     - string: the label of the clicked button, or an empty string if the window was closed.

    弹出一个绿色的成功对话框，参数和 info() 相同。
    返回：
     - string：被点击按钮的文字；窗口被关闭时返回空字符串。
    -/
    public static string succeed(Window canvas, string title, string msgText, List<string> buttons, UITheme customTheme=null, int posX=-1, int posY=-1) {
        UITheme t = customTheme;
        if (!t) {
			t.focusBorderColor = RGB(40, 167, 69);
        	t.activeBg = RGB(40, 167, 69);
		}
        return MessageBox.show(canvas, title, msgText, buttons, t, posX, posY);
    }
}

/-
Show a native system message box so dialogs match the rest of the operating system. TYPE_INFO, TYPE_WARNING and TYPE_ERROR pick the icon.

使用操作系统原生的消息框，让对话框和系统其它界面保持一致。TYPE_INFO、TYPE_WARNING、TYPE_ERROR 用来选择图标。
-/
class SystemMessageBox {
    // ★ 避开 Windows 的全局宏 ERROR 和 WARNING，加上 TYPE_ 前缀
    public static int TYPE_INFO = 0x00000001;
    public static int TYPE_WARNING = 0x00000002;
    public static int TYPE_ERROR = 0x00000010;

    private static string show(Window canvas, int type, string title, string msgText, List<string> buttons) {
        return vox_system_messagebox(canvas.getHandle(), type, title, msgText, buttons);
    }

    /-
    Show a native information dialog.
    Args:
     - canvas (Window): the window that owns the dialog.
     - title (string): the heading text.
     - msgText (string): the message body.
     - buttons (List<string>): the button labels.
    Returns:
     - string: the label of the clicked button.

    弹出一个系统原生的信息对话框。
    参数：
     - canvas (Window)：对话框所属的窗口。
     - title (string)：标题文字。
     - msgText (string)：消息正文。
     - buttons (List<string>)：按钮文字列表。
    返回：
     - string：被点击按钮的文字。
    -/
    public static string info(Window canvas, string title, string msgText, List<string> buttons) {
        return SystemMessageBox.show(canvas, SystemMessageBox.TYPE_INFO, title, msgText, buttons);
    }
    
    /-
    Show a native warning dialog. Arguments are the same as info().
    Returns:
     - string: the label of the clicked button.

    弹出一个系统原生的警告对话框，参数和 info() 相同。
    返回：
     - string：被点击按钮的文字。
    -/
    public static string warning(Window canvas, string title, string msgText, List<string> buttons) {
        return SystemMessageBox.show(canvas, SystemMessageBox.TYPE_WARNING, title, msgText, buttons);
    }
    
    /-
    Show a native error dialog. Arguments are the same as info().
    Returns:
     - string: the label of the clicked button.

    弹出一个系统原生的错误对话框，参数和 info() 相同。
    返回：
     - string：被点击按钮的文字。
    -/
    public static string error(Window canvas, string title, string msgText, List<string> buttons) {
        return SystemMessageBox.show(canvas, SystemMessageBox.TYPE_ERROR, title, msgText, buttons);
    }
}

/- 
Native file or folder picker. Construct it with the picker mode and optional
extension filters, then call open() to get the selected File.

系统原生文件/文件夹选择器。构造时指定模式与扩展名过滤器，调用 open() 返回选中的 File。
-/
class FileDialog {
    public bool isFolder;
    public List<string> extensions;
    public string title;

    public self _init_(bool folder, List<string> exts, string dialogTitle="Open") {
        self.isFolder = folder;
        self.extensions = exts;
        self.title = dialogTitle;
    }

    /-
    Open the native dialog and return the selected File. Canceling returns File("").
    打开原生选择框并返回 File；取消时返回 File("")。
    -/
    public File open() {
        string path = vox_open_file_dialog(self.isFolder, self.extensions, self.title);
        return new File(path);
    }
}

// 8. 进度条 ProgressBar
/-
A horizontal or vertical bar that fills up to show progress from 0.0 to 1.0.

横向或竖向的进度条，用 0.0 到 1.0 的数值表示完成度。
-/
class ProgressBar {
    public int x, y, w, h;
	public void setPosition(int x, int y) { self.x = x; self.y = y; }
	public int getX() { return self.x; }
	public int getY() { return self.y; }
	public void update(Window canvas) {}
    public float value;       // 进度值：0.0 ~ 1.0
    public bool showText;     // 是否显示百分比文字
    public bool vertical;     // ★ 是否为竖向
    public UITheme theme;
    public Font font;
    public int borderRadius;

    public void _init_(int x=0, int y=0, int width=200, int height=20, float val=0.0, bool showText=true, bool vertical=false) {
        self.x = x;
        self.y = y;
        self.w = width;
        self.h = height;
        self.value = val;
        self.showText = showText;
        self.vertical = vertical; // ★ 初始化
        self.theme = defaultUITheme;
        self.borderRadius = 4;
        self.font = new Font("Microsoft YaHei", 12);
        self.setValue(val);
    }

    /-
    Set the progress, clamped to the 0.0 to 1.0 range.
    Args:
     - val (float): the new progress value.

    设置进度，超出范围会自动收进 0.0 到 1.0。
    参数：
     - val (float)：新的进度值。
    -/
    public void setValue(float val) {
        self.value = val;
        if (self.value < 0.0) self.value = 0.0;
        if (self.value > 1.0) self.value = 1.0;
    }

    /-
    Get the current progress.
    Returns:
     - float: a value from 0.0 to 1.0.

    获取当前进度。
    返回：
     - float：0.0 到 1.0 之间的值。
    -/
    public float getValue() {
        return self.value;
    }

    /-
    Choose the font used for the percentage text.
    Args:
     - font (Font): the text font.

    设置百分比文字使用的字体。
    参数：
     - font (Font)：文字字体。
    -/
    public void setFont(Font font) {
        self.font = font;
    }

    /-
    Pick the UITheme used for the track, fill and text.
    Args:
     - theme (UITheme): the theme to apply.

    设置进度条轨道、填充和文字使用的主题。
    参数：
     - theme (UITheme)：要应用的主题。
    -/
    public void setTheme(UITheme theme) {
        self.theme = theme;
    }

    /-
    Draw the track, the filled part and the optional percentage text.
    Args:
     - canvas (Window): the window to draw on.

    画出轨道、填充部分和可选的百分比文字。
    参数：
     - canvas (Window)：要绘制的窗口。
    -/
    public void draw(Window canvas) {
        // 1. 绘制底色（轨道）
        Draw.roundRect(canvas, self.x, self.y, self.w, self.h, self.borderRadius, self.theme.normalBg, true);
        
        // 2. 绘制填充进度
        if (self.vertical) {
            // ★ 竖向逻辑：从下往上画
            int fillH = (int)(self.h * self.value);
            if (fillH > 0) {
                int fillY = self.y + self.h - fillH;
                Draw.roundRect(canvas, self.x, fillY, self.w, fillH, self.borderRadius, self.theme.activeBg, true);
            }
        } else {
            // ★ 横向逻辑：从左往右画
            int fillW = (int)(self.w * self.value);
            if (fillW > 0) {
                Draw.roundRect(canvas, self.x, self.y, fillW, self.h, self.borderRadius, self.theme.activeBg, true);
            }
        }

        // 3. 绘制外边框
        Draw.roundRect(canvas, self.x, self.y, self.w, self.h, self.borderRadius, self.theme.borderColor, false, 1);

        // 4. 绘制文字（竖向时文字可能会超出，如果不想要可以传 showText=false）
        if (self.showText) {
            int percent = (int)(self.value * 100);
            string text = (string)percent + "%";
            int textW = Draw.measureText(canvas, text, self.font);
            int textX = self.x + (self.w - textW) / 2;
            int textY = self.y + (self.h - self.font.getSize()) / 2 - 2;
            
            Draw.text(canvas, text, textX, textY, self.theme.textColor, self.font);
        }
    }
}

// 9. 滑动条 Slider
/-
A draggable knob on a track that picks a number in a range, horizontal or vertical.

一条带滑块的轨道，用来在范围内选数值，横竖都可以 😊
-/
class Slider {
    public int x, y, w, h;
	public void setPosition(int x, int y) { self.x = x; self.y = y; }
	public int getX() { return self.x; }
	public int getY() { return self.y; }
    public float minValue;
    public float maxValue;
    public float value;
    public bool vertical;     // ★ 新增：是否为竖向
    public UITheme theme;
    
    private bool isDragging;
    private int knobRadius;

    // 注意：竖向时，你传入的 width 实际上代表它的高度长度
    public void _init_(int x=0, int y=0, int width=200, float min=0.0, float max=1.0, float val=0.0, bool vertical=false) {
        self.x = x;
        self.y = y;
        self.vertical = vertical; 
        
        if (self.vertical) {
            self.w = 24;          // 竖向时轨道宽度固定
            self.h = width;       // 传入的 width 变成高度
        } else {
            self.w = width;
            self.h = 24;          // 横向时轨道高度固定
        }
        
        self.minValue = min;
        self.maxValue = max;
        self.theme = defaultUITheme;
        self.isDragging = false;
        self.knobRadius = 10;
        
        self.setValue(val);
    }

    /-
    Set the value, clamped to the current range.
    Args:
     - val (float): the new value.

    设置数值，超出范围会自动收进当前范围。
    参数：
     - val (float)：新的数值。
    -/
    public void setValue(float val) {
        self.value = val;
        if (self.value < self.minValue) self.value = self.minValue;
        if (self.value > self.maxValue) self.value = self.maxValue;
    }

    /-
    Get the current value.
    Returns:
     - float: the value between min and max.

    获取当前数值。
    返回：
     - float：min 和 max 之间的数值。
    -/
    public float getValue() {
        return self.value;
    }

    /-
    Change the minimum and maximum, then keep the value inside them.
    Args:
     - min (float): the new minimum.
     - max (float): the new maximum.

    修改最小值和最大值，并把当前数值收进新范围。
    参数：
     - min (float)：新的最小值。
     - max (float)：新的最大值。
    -/
    public void setRange(float min, float max) {
        self.minValue = min;
        self.maxValue = max;
        self.setValue(self.value);
    }

    /-
    Pick the UITheme used for the track, fill and knob.
    Args:
     - theme (UITheme): the theme to apply.

    选择滑动条轨道、填充和滑块使用的主题。
    参数：
     - theme (UITheme)：要应用的主题。
    -/
    public void setTheme(UITheme theme) {
        self.theme = theme;
    }

    /-
    Handle dragging and the hover cursor for this frame. Drawing is left to draw().
    Args:
     - canvas (Window): the window being drawn.

    处理这一帧的拖动和悬停光标；绘制交给 draw()。
    参数：
     - canvas (Window)：正在绘制的窗口。
    -/
    public void update(Window canvas) {
        int mx = mouseX(canvas);
        int my = mouseY(canvas);
        
        float range = self.maxValue - self.minValue;
        if (range <= 0.0001) range = 1.0;
        float pct = (self.value - self.minValue) / range;
        
        int trackLen = (self.vertical ? self.h : self.w) - self.knobRadius * 2;
        int centerX = self.x + self.w / 2;
        int centerY = self.y + self.h / 2;
        
        // 计算滑块位置
        int knobX, knobY;
        if (self.vertical) {
            knobX = centerX;
            knobY = self.y + self.h - self.knobRadius - (int)(trackLen * pct);
        } else {
            knobX = self.x + self.knobRadius + (int)(trackLen * pct);
            knobY = centerY;
        }

        bool hoveredKnob = collision.isCollisionPointRect(mx, my, knobX - self.knobRadius, knobY - self.knobRadius, self.knobRadius * 2, self.knobRadius * 2);
        bool hoveredTrack = collision.isCollisionPointRect(mx, my, self.x, self.y, self.w, self.h);

        if (hoveredTrack || hoveredKnob) {
            setCursor(CURSOR_HAND);
        }

        if (keyDown(MOUSE_LEFT) && !ui_dragging && hoveredTrack) {
            ui_dragging = true;
            self.isDragging = true;
        }

        // 拖动逻辑
        if (self.isDragging && pressed(MOUSE_LEFT)) {
            if (self.vertical) {
                // ★ 竖向拖动：从底部向上算
                int relY = (self.y + self.h - self.knobRadius) - my;
                if (relY < 0) relY = 0;
                if (relY > trackLen) relY = trackLen;
                float newPct = (float)relY / (float)trackLen;
                self.value = self.minValue + newPct * range;
            } else {
                // ★ 横向拖动：从左向右算
                int relX = mx - self.x - self.knobRadius;
                if (relX < 0) relX = 0;
                if (relX > trackLen) relX = trackLen;
                float newPct = (float)relX / (float)trackLen;
                self.value = self.minValue + newPct * range;
            }
            
            if (self.value < self.minValue) self.value = self.minValue;
            if (self.value > self.maxValue) self.value = self.maxValue;
        }

        if (!pressed(MOUSE_LEFT)) {
            if (self.isDragging) {
                ui_dragging = false;
                self.isDragging = false;
            }
        }
    }

    /-
    Draw the track, the filled part and the knob.
    Args:
     - canvas (Window): the window to draw on.

    画出轨道、填充部分和滑块。
    参数：
     - canvas (Window)：要绘制的窗口。
    -/
    public void draw(Window canvas) {
        float range = self.maxValue - self.minValue;
        if (range <= 0.0001) range = 1.0;
        float pct = (self.value - self.minValue) / range;
        
        int trackLen = (self.vertical ? self.h : self.w) - self.knobRadius * 2;
        int centerX = self.x + self.w / 2;
        int centerY = self.y + self.h / 2;
        int trackH = 6;

        if (self.vertical) {
            // ★ 绘制竖向轨道
            int trackX = centerX - trackH / 2;
            int trackY = self.y + self.knobRadius;
            Draw.roundRect(canvas, trackX, trackY, trackH, trackLen, 3, self.theme.normalBg, true);
            Draw.roundRect(canvas, trackX, trackY, trackH, trackLen, 3, self.theme.borderColor, false, 1);
            
            // 竖向填充（从下往上）
            int fillH = (int)(trackLen * pct);
            if (fillH > 0) {
                int fillY = trackY + trackLen - fillH;
                Draw.roundRect(canvas, trackX, fillY, trackH, fillH, 3, self.theme.activeBg, true);
            }
            
            // 竖向圆点
            int knobY = trackY + trackLen - fillH;
            Draw.circle(canvas, centerX, knobY, self.knobRadius + 1, self.theme.borderColor, true, 1);
            Color knobColor = (self.isDragging || collision.isCollisionPointRect(mouseX(canvas), mouseY(canvas), centerX - self.knobRadius, knobY - self.knobRadius, self.knobRadius*2, self.knobRadius*2)) 
                              ? self.theme.activeBg : window.RGB(255, 255, 255);
            Draw.circle(canvas, centerX, knobY, self.knobRadius, knobColor, true, 1);
        } else {
            // ★ 绘制横向轨道
            int trackX = self.x + self.knobRadius;
            int trackY = centerY - trackH / 2;
            Draw.roundRect(canvas, trackX, trackY, trackLen, trackH, 3, self.theme.normalBg, true);
            Draw.roundRect(canvas, trackX, trackY, trackLen, trackH, 3, self.theme.borderColor, false, 1);
            
            // 横向填充（从左往右）
            int fillW = (int)(trackLen * pct);
            if (fillW > 0) {
                Draw.roundRect(canvas, trackX, trackY, fillW, trackH, 3, self.theme.activeBg, true);
            }
            
            // 横向圆点
            int knobX = trackX + fillW;
            Draw.circle(canvas, knobX, centerY, self.knobRadius + 1, self.theme.borderColor, true, 1);
            Color knobColor = (self.isDragging || collision.isCollisionPointRect(mouseX(canvas), mouseY(canvas), knobX - self.knobRadius, centerY - self.knobRadius, self.knobRadius*2, self.knobRadius*2)) 
                              ? self.theme.activeBg : window.RGB(255, 255, 255);
            Draw.circle(canvas, knobX, centerY, self.knobRadius, knobColor, true, 1);
        }
    }
}

// 10. 滑动开关 Switch
/-
An on and off switch with a sliding knob and a smooth animation.

一个带滑动动画的开关，开和关都滑得很顺。
-/
class Switch {
    public int x, y, w, h;
	public void setPosition(int x, int y) { self.x = x; self.y = y; }
	public int getX() { return self.x; }
	public int getY() { return self.y; }
    public bool checked;      // 当前状态（开/关）
    public UITheme theme;
    
    private float animProgress; // 动画进度：0.0 到 1.0
    private bool isDragging;

    public void _init_(int x=0, int y=0, int width=50, bool isChecked=false) {
        self.x = x;
        self.y = y;
        self.w = width;
        self.h = width / 2;       // 高度自动设为宽度的一半，保持美观比例
        self.checked = isChecked;
        self.theme = defaultUITheme;
        self.isDragging = false;
        
        if (self.checked) {
            self.animProgress = 1.0;
        } else {
            self.animProgress = 0.0;
        }
    }

    /-
    Turn the switch on or off. The knob animates to the new spot.
    Args:
     - state (bool): true for on, false for off.

    打开或关闭开关，滑块会滑到新位置。
    参数：
     - state (bool)：true 为开，false 为关。
    -/
    public void setChecked(bool state) {
        self.checked = state;
    }

    /-
    Check whether the switch is on.
    Returns:
     - bool: true when on.

    检查开关是否打开。
    返回：
     - bool：打开时返回 true。
    -/
    public bool isChecked() {
        return self.checked;
    }

    /-
    Flip the switch between on and off.

    在开和关之间切换。
    -/
    public void toggle() {
        self.checked = !self.checked;
    }

    /-
    Pick the UITheme used for the track and knob.
    Args:
     - theme (UITheme): the theme to apply.

    选择开关轨道和滑块使用的主题。
    参数：
     - theme (UITheme)：要应用的主题。
    -/
    public void setTheme(UITheme theme) {
        self.theme = theme;
    }

    private int dragStartX;
    private bool isActuallyMoving; // 用来记录是否真的发生了拖动

    /-
    Handle clicking and dragging for this frame, then animate the knob.
    Args:
     - canvas (Window): the window being drawn.

    处理这一帧的点击和拖动，并让滑块平滑动画。
    参数：
     - canvas (Window)：正在绘制的窗口。
    -/
    public void update(Window canvas) {
        int mx = mouseX(canvas);
        int my = mouseY(canvas);
        bool hovered = collision.isCollisionPointRect(mx, my, self.x, self.y, self.w, self.h);

        if (hovered) {
            setCursor(CURSOR_HAND);
        }

        int padding = 2;
        int knobRadius = self.h / 2 - padding;
        int minKnobX = self.x + padding + knobRadius;
        int maxKnobX = self.x + self.w - padding - knobRadius;
        
        // 1. 鼠标按下
        if (keyDown(MOUSE_LEFT) && !ui_dragging && hovered) {
            ui_dragging = true;
            self.isDragging = true;
            self.isActuallyMoving = false; // 重置移动标志
            self.dragStartX = mx;          // 记录按下时的 X 坐标
        }

        // 2. 鼠标按住并移动
        if (self.isDragging && pressed(MOUSE_LEFT)) {
            // 如果鼠标移动超过了 3 像素，判定为真正的拖拽
            int moveDist = mx - self.dragStartX;
            if (moveDist < 0) moveDist = -moveDist; // 绝对值
            
            if (moveDist > 3) {
                self.isActuallyMoving = true;
            }

            if (self.isActuallyMoving) {
                float trackLen = maxKnobX - minKnobX;
                float pct = (mx - minKnobX) / trackLen;
                if (pct < 0.0) pct = 0.0;
                if (pct > 1.0) pct = 1.0;
                self.animProgress = pct;
            }
        }

        // 3. 鼠标松开
        if (self.isDragging && !pressed(MOUSE_LEFT)) {
            ui_dragging = false;
            self.isDragging = false;
            
            if (self.isActuallyMoving) {
                // 如果刚才是在拖拽，根据最终停靠的位置决定状态
                self.checked = (self.animProgress > 0.5);
            } else {
                // 如果刚才只是单纯点了一下，直接反转状态
                self.checked = !self.checked;
            }
        }

        // 4. 动画平滑过渡
        if (!self.isDragging) {
            float target = self.checked ? 1.0 : 0.0;
            self.animProgress += (target - self.animProgress) * 0.25;
            
            if (self.animProgress > 0.995) self.animProgress = 1.0;
            if (self.animProgress < 0.005) self.animProgress = 0.0;
        }
    }

    /-
    Draw the track, the animated color and the white knob.
    Args:
     - canvas (Window): the window to draw on.

    画出轨道、渐变的颜色和白色滑块。
    参数：
     - canvas (Window)：要绘制的窗口。
    -/
    public void draw(Window canvas) {
        int padding = 2;
        int knobRadius = self.h / 2 - padding;
        
        // 1. 轨道背景颜色插值 (灰色 -> 主题色)
        Color bgOff = self.theme.normalBg;
        Color bgOn = self.theme.activeBg;
        
        int r = (int)(bgOff.r + (bgOn.r - bgOff.r) * self.animProgress);
        int g = (int)(bgOff.g + (bgOn.g - bgOff.g) * self.animProgress);
        int b = (int)(bgOff.b + (bgOn.b - bgOff.b) * self.animProgress);
        Color trackColor = window.RGB(r, g, b);
        
        // 2. 绘制轨道
        Draw.roundRect(canvas, self.x, self.y, self.w, self.h, self.h / 2, trackColor, true);
        Draw.roundRect(canvas, self.x, self.y, self.w, self.h, self.h / 2, self.theme.borderColor, false, 1);

        // 3. 计算并绘制滑块
        int minKnobX = self.x + padding + knobRadius;
        int maxKnobX = self.x + self.w - padding - knobRadius;
        int knobX = minKnobX + (int)((maxKnobX - minKnobX) * self.animProgress);
        int knobY = self.y + self.h / 2;

        // 阴影效果（可选，让它更立体）
        Draw.circle(canvas, knobX, knobY + 1, knobRadius + 1, window.RGBA(0, 0, 0, 60), true, 1);
        // 白色主体
        Draw.circle(canvas, knobX, knobY, knobRadius, window.RGB(255, 255, 255), true, 1);
    }
}

// 11. 列表项 ListItem
/-
One row in a ListBox: some text, an optional icon and its selected state.

列表框里的一行：一段文字、一个可选图标，以及它是否被选中。
-/
class ListItem {
    public string text;
    public window.Image? iconImage;
    public window.SVG? iconSvg;
    public bool selected;
    public bool selectable;

    public void _init_(string text, window.Image? img = null, window.SVG? svg = null, bool selectable = true) {
        self.text = text;
        self.iconImage = img;
        self.iconSvg = svg;
        self.selected = false;
        self.selectable = selectable;
    }
}

// 12. 列表框 ListBox
/-
A scrollable list with single, Shift-range and Alt-toggle selection.

一个可滚动的列表，支持单选、Shift 连选和 Alt 点选。
-/
class ListBox {
    public int x, y, w, h;
	public void setPosition(int x, int y) { self.x = x; self.y = y; }
	public int getX() { return self.x; }
	public int getY() { return self.y; }
    public UITheme theme;
    public Font font;
    public List<ListItem> items;
    
    public bool enableShiftSelect;
    public bool enableAltSelect;
    
    private float scrollOffset;
    private int itemHeight;
    private int lastSelectedIndex;
    
    private bool isDraggingScrollbar;
    private int dragStartY;
    private float dragStartScroll;

    public void _init_(int x=0, int y=0, int width=200, int height=300, bool shiftSel=false, bool altSel=false) {
        self.x = x; self.y = y; self.w = width; self.h = height;
        self.enableShiftSelect = shiftSel;
        self.enableAltSelect = altSel;
        
        self.items = [];
        self.itemHeight = 32;
        self.theme = defaultUITheme;
        self.font = new Font("Microsoft YaHei", 14);
        
        self.scrollOffset = 0.0;
        self.lastSelectedIndex = -1;
        self.isDraggingScrollbar = false;
    }

    /-
    Turn Shift-range and Alt-toggle selection on or off.
    Args:
     - shift (bool): allow Shift to select a range.
     - alt (bool): allow Alt to toggle single rows.

    开启或关闭 Shift 连选和 Alt 点选。
    参数：
     - shift (bool)：允许按 Shift 选中一段。
     - alt (bool)：允许按 Alt 逐行切换选中。
    -/
    public void setMultiSelect(bool shift, bool alt) {
        self.enableShiftSelect = shift;
        self.enableAltSelect = alt;
    }

    /-
    Append a row to the list.
    Args:
     - text (string): the row text.
     - img (window.Image): optional image icon.
     - svg (window.SVG): optional SVG icon.
     - selectable (bool): false makes the row non-selectable.

    在列表末尾加一行。
    参数：
     - text (string)：这一行的文字。
     - img (window.Image)：可选的图片图标。
     - svg (window.SVG)：可选的 SVG 图标。
     - selectable (bool)：传 false 时这一行不能被选中。
    -/
    public void addItem(string text, window.Image? img = null, window.SVG? svg = null, bool selectable = true) {
        self.items.add(new ListItem(text, img, svg, selectable));
    }

    /-
    Get all selected rows.
    Returns:
     - FinalList<ListItem>: the selected ListItem objects.

    获取所有被选中的行。
    返回：
     - FinalList<ListItem>：选中的 ListItem 对象。
    -/
    public FinalList<ListItem> getSelectedItems() {
        FinalList<ListItem> result = [];
        for (int i = 0; i < self.items.size(); i++) {
            if (self.items[i].selected) result.add(self.items[i]);
        }
        return result;
    }

	// 返回选中项的文字列表
    /-
    Get the text of all selected rows.
    Returns:
     - FinalList<string>: the selected texts.

    获取所有被选中行的文字。
    返回：
     - FinalList<string>：选中的文字列表。
    -/
    public FinalList<string> getSelectedTexts() {
        FinalList<string> result = [];
        for (int i = 0; i < self.items.size(); i++) {
            if (self.items[i].selected) result.add(self.items[i].text);
        }
        return result;
    }

    /-
    Handle the wheel, the scrollbar and row clicks for this frame.
    Args:
     - canvas (Window): the window being drawn.

    处理这一帧的滚轮、滚动条和行点击。
    参数：
     - canvas (Window)：正在绘制的窗口。
    -/
    public void update(Window canvas) {
        if (self.items.size() == 0) return;

        int totalHeight = self.items.size() * self.itemHeight;
        float maxScroll = totalHeight - self.h;
        if (maxScroll < 0.0) maxScroll = 0.0;

        int mx = mouseX(canvas);
        int my = mouseY(canvas);
        bool hovered = collision.isCollisionPointRect(mx, my, self.x, self.y, self.w, self.h);
        bool hitScrollbar = collision.isCollisionPointRect(mx, my, self.x + self.w - 12, self.y, 12, self.h);

        // 滚轮处理
        if (hovered) {
            float wheelY = window.mouseWheelY();
            if (wheelY != 0.0) {
                self.scrollOffset -= wheelY * 30.0;
            }
        }

        // 滚动条拖拽
        if (maxScroll > 0.0) {
            int sbX = self.x + self.w - 12;
            float trackH = self.h - 4.0;
            float thumbH = (self.h / totalHeight) * trackH;
            if (thumbH < 20.0) thumbH = 20.0;
            
            float thumbY = self.y + 2 + (self.scrollOffset / maxScroll) * (trackH - thumbH);

            if (keyDown(MOUSE_LEFT) && hitScrollbar && !ui_dragging) {
                ui_dragging = true;
                if (my >= thumbY && my <= thumbY + thumbH) {
                    self.isDraggingScrollbar = true;
                    self.dragStartY = my;
                    self.dragStartScroll = self.scrollOffset;
                } else {
                    float pct = (my - self.y - 2 - thumbH / 2.0) / (trackH - thumbH);
                    if (pct < 0.0) pct = 0.0;
                    if (pct > 1.0) pct = 1.0;
                    self.scrollOffset = pct * maxScroll;
                }
            }

            if (self.isDraggingScrollbar && pressed(MOUSE_LEFT)) {
                float deltaY = my - self.dragStartY;
                self.scrollOffset = self.dragStartScroll + (deltaY / (trackH - thumbH)) * maxScroll;
            }
            
            if (!pressed(MOUSE_LEFT)) {
                if (self.isDraggingScrollbar) ui_dragging = false;
                self.isDraggingScrollbar = false;
            }
        }

        // 边界限制
        if (self.scrollOffset < 0.0) self.scrollOffset = 0.0;
        if (self.scrollOffset > maxScroll) self.scrollOffset = maxScroll;

        // ★ 修复：去掉了 !ui_dragging 拦截，只要点中列表项就生效
        if (keyDown(MOUSE_LEFT) && hovered && !hitScrollbar && !self.isDraggingScrollbar) {
            int clickIdx = (int)((my - self.y + self.scrollOffset) / self.itemHeight);
            
            if (clickIdx >= 0 && clickIdx < self.items.size()) {
                if (self.items[clickIdx].selectable) {
                    bool shiftPressed = pressed(window.KEY_SHIFT);
                    bool altPressed = pressed(window.KEY_ALT);

                    if (shiftPressed && self.enableShiftSelect && self.lastSelectedIndex != -1) {
                        if (!(altPressed && self.enableAltSelect)) {
                            for (int i = 0; i < self.items.size(); i++) self.items[i].selected = false;
                        }
                        int start = self.lastSelectedIndex;
                        int end = clickIdx;
                        if (start > end) { int tmp = start; start = end; end = tmp; }
                        for (int i = start; i <= end; i++) {
                            if (self.items[i].selectable) self.items[i].selected = true;
                        }
                    } else if (altPressed && self.enableAltSelect) {
                        self.items[clickIdx].selected = !self.items[clickIdx].selected;
                        self.lastSelectedIndex = clickIdx;
                    } else {
                        for (int i = 0; i < self.items.size(); i++) self.items[i].selected = false;
                        self.items[clickIdx].selected = true;
                        self.lastSelectedIndex = clickIdx;
                    }
                }
            }
        }
    }

    /-
    Draw the rows, their icons, the selection highlight and the scrollbar.
    Args:
     - canvas (Window): the window to draw on.

    画出每一行、图标、选中高光和滚动条。
    参数：
     - canvas (Window)：要绘制的窗口。
    -/
    public void draw(Window canvas) {
        Draw.roundRect(canvas, self.x, self.y, self.w, self.h, self.theme.borderRadius, self.theme.normalBg, true);
        Draw.roundRect(canvas, self.x, self.y, self.w, self.h, self.theme.borderRadius, self.theme.borderColor, false, 1);

        // 外层裁剪：防止滚动的列表超出范围
        Draw.setClip(canvas, self.x + 1, self.y + 1, self.w - 2, self.h - 2);

        for (int i = 0; i < self.items.size(); i++) {
            int itemY = self.y + (int)(i * self.itemHeight - self.scrollOffset);
            if (itemY + self.itemHeight < self.y || itemY > self.y + self.h) continue;

            ListItem item = self.items[i];
            bool isHovered = collision.isCollisionPointRect(mouseX(canvas), mouseY(canvas), self.x, itemY, self.w - 12, self.itemHeight) 
                             && collision.isCollisionPointRect(mouseX(canvas), mouseY(canvas), self.x, self.y, self.w, self.h);
            
            if (item.selected) {
                Draw.rect(canvas, self.x + 1, itemY, self.w - 2, self.itemHeight, self.theme.activeBg, true);
            } else if (isHovered && item.selectable) {
                Draw.rect(canvas, self.x + 1, itemY, self.w - 2, self.itemHeight, self.theme.hoverBg, true);
            }

            int textX = self.x + 10;
            int iconSize = self.itemHeight - 8;
            int iconY = itemY + 4;

            // ★ 使用底层的矩形裁剪，把图标死死限制在这 24x24 的范围内
            if (item.iconImage != null && item.iconImage.getHandle() != 0) {
                // 如果底层支持 Draw.setClip，请把内层裁剪注释掉，直接在框内绘制即可
                Draw.image(canvas, item.iconImage, self.x + 4, iconY, iconSize, iconSize);
                textX += iconSize + 6;
            } else if (item.iconSvg != null && item.iconSvg.getHandle() != 0) {
                // 如果 Draw.svg 依然乱跑，就用外部传参把它卡死
                Draw.svg(canvas, item.iconSvg, self.x + 4, iconY, iconSize, iconSize);
                textX += iconSize + 6;
            }

            // 画文字，使用精确垂直居中计算
            Color txtColor = item.selectable ? self.theme.textColor : self.theme.disabledTextColor;
            int textY = itemY + (self.itemHeight - self.font.getSize()) / 2 - 2;
            Draw.text(canvas, item.text, textX, textY, txtColor, self.font);
        }

        Draw.resetClip(canvas); // 恢复

        // 绘制滚动条
        int totalHeight = self.items.size() * self.itemHeight;
        if (totalHeight > self.h) {
            int sbX = self.x + self.w - 10;
            float trackH = self.h - 4.0;
            float thumbH = (self.h / totalHeight) * trackH;
            if (thumbH < 20.0) thumbH = 20.0;

            float maxScroll = totalHeight - self.h;
            float thumbY = self.y + 2 + (self.scrollOffset / maxScroll) * (trackH - thumbH);

            Draw.roundRect(canvas, sbX, self.y + 2, 6, trackH, 3, window.RGBA(0, 0, 0, 50), true);
            Color thumbColor = self.isDraggingScrollbar ? self.theme.activeBg : self.theme.borderColor;
            Draw.roundRect(canvas, sbX, (int)thumbY, 6, (int)thumbH, 3, thumbColor, true);
        }
    }
}

class Panel {
	public int x, y, w, h;
	public string title;
	public bool visible;
	public bool resizable;
	public Color titleColor;
	public Color bodyColor;
	public Color borderColor;
	public Color titleTextColor;
	public Color closeColor;
	public Image titleImage;
	public SVG titleSvg;
	public Image bodyImage;
	public SVG bodySvg;
	public Font titleFont;

	private int titleHeight;
	private int closeSize;
	private int handleSize;
	private List<any> _drawHooks;
	private List<any> _updateHooks;
	private List<int> _relX;
	private List<int> _relY;
	private int _count;
	private int _mode;
	private int _startMouseX;
	private int _startMouseY;
	private int _startX;
	private int _startY;
	private int _startW;
	private int _startH;
	private any _closeCallback;
	private bool _hasCloseCallback;
	private bool _closed;

	public void _init_(int x=0, int y=0, int width=360, int height=260, string title="Panel") {
		self.x = x;
		self.y = y;
		self.w = width;
		self.h = height;
		self.title = title;
		self.visible = true;
		self.resizable = true;
		self.titleColor = RGB(0, 122, 204);
		self.bodyColor = RGB(238, 238, 238);
		self.borderColor = RGB(110, 110, 110);
		self.titleTextColor = RGB(255, 255, 255);
		self.closeColor = RGB(255, 255, 255);
		self.titleImage = new Image();
		self.titleSvg = new SVG();
		self.bodyImage = new Image();
		self.bodySvg = new SVG();
		self.titleFont = new Font();
		self.titleHeight = 30;
		self.closeSize = 24;
		self.handleSize = 10;
		self._drawHooks = [];
		self._updateHooks = [];
		self._relX = [];
		self._relY = [];
		self._count = 0;
		self._mode = 0;
		self._hasCloseCallback = false;
		self._closed = false;
	}

	private void _register(any drawFn, any updateFn) {
		self._drawHooks.add(drawFn);
		self._updateHooks.add(updateFn);
		self._count++;
	}

	private int _localX(int value) {
		return self.x + 4 + value;
	}

	private int _localY(int value) {
		return self.y + self.titleHeight + 4 + value;
	}

	public void add(ref Button item) {
		self._relX.add(item.getX());
		self._relY.add(item.getY());
		self._register(
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.draw(w); },
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.update(w); }
		);
	}

	public void add(ref Input item) {
		self._relX.add(item.getX());
		self._relY.add(item.getY());
		self._register(
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.draw(w); },
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.update(w); }
		);
	}

	public void add(ref Checkbox item) {
		self._relX.add(item.getX());
		self._relY.add(item.getY());
		self._register(
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.draw(w); },
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.update(w); }
		);
	}

	public void add(ref Select item) {
		self._relX.add(item.getX());
		self._relY.add(item.getY());
		self._register(
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.draw(w); },
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.update(w); }
		);
	}

	public void add(ref Label item) {
		self._relX.add(item.getX());
		self._relY.add(item.getY());
		self._register(
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.draw(w); },
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.update(w); }
		);
	}

	public void add(ref ColorPicker item) {
		self._relX.add(item.getX());
		self._relY.add(item.getY());
		self._register(
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.draw(w); },
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.update(w); }
		);
	}

	public void add(ref ProgressBar item) {
		self._relX.add(item.getX());
		self._relY.add(item.getY());
		self._register(
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.draw(w); },
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.update(w); }
		);
	}

	public void add(ref Slider item) {
		self._relX.add(item.getX());
		self._relY.add(item.getY());
		self._register(
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.draw(w); },
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.update(w); }
		);
	}

	public void add(ref Switch item) {
		self._relX.add(item.getX());
		self._relY.add(item.getY());
		self._register(
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.draw(w); },
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.update(w); }
		);
	}

	public void add(ref ListBox item) {
		self._relX.add(item.getX());
		self._relY.add(item.getY());
		self._register(
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.draw(w); },
			() => ref { item.setPosition(_panelBodyX + _panelRelX, _panelBodyY + _panelRelY); Window w = new Window(_panelCanvasHandle, true); item.update(w); }
		);
	}

	public int childCount() { return self._count; }

	public void clear() {
		self._drawHooks.clear();
		self._updateHooks.clear();
		self._relX.clear();
		self._relY.clear();
		self._count = 0;
	}

	public void setTitle(string title) { self.title = title; }
	public void setTitleColor(Color color) { self.titleColor = color; }
	public void setBodyColor(Color color) { self.bodyColor = color; }
	public void setBorderColor(Color color) { self.borderColor = color; }
	public void setTitleTextColor(Color color) { self.titleTextColor = color; }
	public void setCloseColor(Color color) { self.closeColor = color; }
	public void setTitleImage(Image img) { self.titleImage = img; }
	public void setTitleSvg(SVG svgObj) { self.titleSvg = svgObj; }
	public void setBodyImage(Image img) { self.bodyImage = img; }
	public void setBodySvg(SVG svgObj) { self.bodySvg = svgObj; }
	public void setTitleFont(Font font) { self.titleFont = font; }
	public void setResizable(bool value) { self.resizable = value; }
	public bool isResizable() { return self.resizable; }
	public bool isVisible() { return self.visible; }
	public void show() { self.visible = true; self._closed = false; }
	public void hide() { self.visible = false; }

	public void close() {
		if (self._closed) return;
		self._closed = true;
		self.hide();
		if (self._hasCloseCallback) {
			any cb = self._closeCallback;
			cb();
		}
	}

	public void setPosition(int x, int y) {
		self.x = x;
		self.y = y;
	}

	public void setSize(int width, int height) {
		self.w = width < 160 ? 160 : width;
		self.h = height < 100 ? 100 : height;
	}

	public int getX() { return self.x; }
	public int getY() { return self.y; }
	public int getWidth() { return self.w; }
	public int getHeight() { return self.h; }

	public void onClose(any callback) {
		self._closeCallback = callback;
		self._hasCloseCallback = true;
	}

	private bool _inside(int px, int py, int rx, int ry, int rw, int rh) {
		return px >= rx && px <= rx + rw && py >= ry && py <= ry + rh;
	}

	private int _cornerAt(int mx, int my) {
		if (!self.resizable) return 0;
		int hs = self.handleSize;
		if (self._inside(mx, my, self.x, self.y, hs, hs)) return 2;
		if (self._inside(mx, my, self.x + self.w - hs, self.y, hs, hs)) return 3;
		if (self._inside(mx, my, self.x, self.y + self.h - hs, hs, hs)) return 4;
		if (self._inside(mx, my, self.x + self.w - hs, self.y + self.h - hs, hs, hs)) return 5;
		return 0;
	}

	private bool _closeHit(int mx, int my) {
		return self._inside(mx, my, self.x + self.w - self.closeSize - 4,
		                    self.y + 3, self.closeSize, self.closeSize);
	}

	private bool _titleHit(int mx, int my) {
		return self._inside(mx, my, self.x, self.y, self.w - self.closeSize - 6,
		                    self.titleHeight);
	}

	public void update(Window canvas) {
		if (!self.visible) return;
		_panelCanvasHandle = canvas.getHandle();
		_panelBodyX = self.x + 4;
		_panelBodyY = self.y + self.titleHeight + 4;
		int mx = mouseX(canvas);
		int my = mouseY(canvas);

		if (self._mode == 0) {
			int corner = self._cornerAt(mx, my);
			if (corner == 2 || corner == 5) {
				setCursor(CURSOR_SIZE_NWSE);
			} else if (corner == 3 || corner == 4) {
				setCursor(CURSOR_SIZE_NESW);
			} else if (self._closeHit(mx, my)) {
				setCursor(CURSOR_HAND);
			} else if (self._titleHit(mx, my)) {
				setCursor(CURSOR_SIZE_ALL);
			}
		}

		if (keyDown(MOUSE_LEFT)) {
			int corner = self._cornerAt(mx, my);
			if (self._closeHit(mx, my)) {
				self.close();
				return;
			}
			if (corner != 0) {
				self._mode = corner;
				self._startMouseX = mx;
				self._startMouseY = my;
				self._startX = self.x;
				self._startY = self.y;
				self._startW = self.w;
				self._startH = self.h;
			} else if (self._titleHit(mx, my)) {
				self._mode = 1;
				self._startMouseX = mx;
				self._startMouseY = my;
				self._startX = self.x;
				self._startY = self.y;
			}
		}

		if (pressed(MOUSE_LEFT) && self._mode != 0) {
			int dx = mx - self._startMouseX;
			int dy = my - self._startMouseY;
			if (self._mode == 1) {
				self.setPosition(self._startX + dx, self._startY + dy);
			} else {
				int nx = self._startX;
				int ny = self._startY;
				int nw = self._startW;
				int nh = self._startH;
				if (self._mode == 2) { nx += dx; ny += dy; nw -= dx; nh -= dy; }
				else if (self._mode == 3) { ny += dy; nw += dx; nh -= dy; }
				else if (self._mode == 4) { nx += dx; nw -= dx; nh += dy; }
				else if (self._mode == 5) { nw += dx; nh += dy; }

				if (nw < 160) { if (self._mode == 2 || self._mode == 4) nx = self._startX + (self._startW - 160); nw = 160; }
				if (nh < 100) { if (self._mode == 2 || self._mode == 3) ny = self._startY + (self._startH - 100); nh = 100; }
				self.setPosition(nx, ny);
				self.setSize(nw, nh);
			}
		} else {
			self._mode = 0;
		}

		for (int i = 0; i < self._updateHooks.size(); i++) {
			_panelRelX = self._relX[i];
			_panelRelY = self._relY[i];
			any hook = self._updateHooks[i];
			hook();
		}
	}

	public void draw(Window canvas) {
		if (!self.visible) return;
		_panelCanvasHandle = canvas.getHandle();
		_panelBodyX = self.x + 4;
		_panelBodyY = self.y + self.titleHeight + 4;

		Draw.roundRect(canvas, self.x + 3, self.y + 3, self.w, self.h, 8,
		               RGBA(0, 0, 0, 45), true);
		Draw.roundRect(canvas, self.x, self.y, self.w, self.h, 8,
		               self.bodyColor, true);

		if (self.bodyImage.getHandle() != 0) {
			Draw.image(canvas, self.bodyImage, self.x + 2, self.y + self.titleHeight,
			           self.w - 4, self.h - self.titleHeight - 2);
		} else if (self.bodySvg.getHandle() != 0) {
			Draw.svg(canvas, self.bodySvg, self.x + 2, self.y + self.titleHeight,
			         self.w - 4, self.h - self.titleHeight - 2);
		}

		for (int i = 0; i < self._drawHooks.size(); i++) {
			_panelRelX = self._relX[i];
			_panelRelY = self._relY[i];
			any hook = self._drawHooks[i];
			hook();
		}

		if (self.titleImage.getHandle() != 0) {
			Draw.image(canvas, self.titleImage, self.x, self.y, self.w, self.titleHeight);
		} else if (self.titleSvg.getHandle() != 0) {
			Draw.svg(canvas, self.titleSvg, self.x, self.y, self.w, self.titleHeight);
		} else {
			Draw.rect(canvas, self.x, self.y, self.w, self.titleHeight, self.titleColor, true);
		}

		if (self.title.size() > 0) {
			Draw.text(canvas, self.title, self.x + 12, self.y + 7,
			          self.titleTextColor, self.titleFont);
		}

		int cx = self.x + self.w - self.closeSize / 2 - 4;
		int cy = self.y + self.titleHeight / 2;
		Draw.line(canvas, cx - 5, cy - 5, cx + 5, cy + 5, self.closeColor, 2);
		Draw.line(canvas, cx + 5, cy - 5, cx - 5, cy + 5, self.closeColor, 2);

		Draw.roundRect(canvas, self.x, self.y, self.w, self.h, 8,
		               self.borderColor, false, 1);
		if (self.resizable) {
			Color grip = RGB(120, 120, 120);
			int hs = self.handleSize;
			Draw.line(canvas, self.x + 2, self.y + 2, self.x + hs - 2, self.y + 2, grip, 1);
			Draw.line(canvas, self.x + 2, self.y + 2, self.x + 2, self.y + hs - 2, grip, 1);
			Draw.line(canvas, self.x + self.w - hs + 2, self.y + 2, self.x + self.w - 2, self.y + 2, grip, 1);
			Draw.line(canvas, self.x + self.w - 2, self.y + 2, self.x + self.w - 2, self.y + hs - 2, grip, 1);
			Draw.line(canvas, self.x + 2, self.y + self.h - 2, self.x + hs - 2, self.y + self.h - 2, grip, 1);
			Draw.line(canvas, self.x + 2, self.y + self.h - hs + 2, self.x + 2, self.y + self.h - 2, grip, 1);
			Draw.line(canvas, self.x + self.w - hs + 2, self.y + self.h - 2, self.x + self.w - 2, self.y + self.h - 2, grip, 1);
			Draw.line(canvas, self.x + self.w - 2, self.y + self.h - hs + 2, self.x + self.w - 2, self.y + self.h - 2, grip, 1);
		}
	}
}

// =========================================================================

// =========================================================================
// ============================== ContextMenu ===============================
// =========================================================================

/-
One row in a ContextMenu. Groups use child ids to build arbitrarily deep
nested menus without recursive object references.

ContextMenu 的一行。分组通过 id 指向子项，支持任意层级嵌套。
-/
class ContextMenuItem {
	public int id;
	public int parentId;
	public int depth;
	public string label;
	public bool isGroup;
	public bool enabled;
	public any action;

	public self _init_(int itemId, int pid, int d, string text,
	                   bool group, any callback) {
		self.id = itemId;
		self.parentId = pid;
		self.depth = d;
		self.label = text;
		self.isGroup = group;
		self.enabled = true;
		self.action = callback;
	}
}

/-
A right-click context menu with animated open/close and nested submenus.

API:
  int g1 = menu.addGroup("Group1");
  int g2 = menu.addGroupTo(g1, "Group2");
  menu.addTo(g2, "test", bool() => { return true; });

  menu.add("test", bool() => { return true; });

  menu.openAtMouse(canvas);
  menu.update(canvas);
  menu.draw(canvas);

  if (menu.hasSelection()) {
      List<string> path = menu.takeSelected(); // ["Group1","Group2","test"]
  }

A leaf callback returns true to accept and close the menu, false to keep it
open. Submenus open to the right by default; call setDirection(-1) for left.

带淡入淡出动画、支持任意层级子菜单的右键菜单。
-/
class ContextMenu {
	public int x, y, w, h;
	public bool visible;
	public UITheme theme;
	public Font font;

	private List<ContextMenuItem> _items;
	private List<int> _openPath;
	private List<int> _menuX;
	private List<int> _menuY;
	private List<string> _selected;
	private bool _hasSelection;
	private int _nextId;
	private int _hoverId;
	private int _rowHeight;
	private int _padding;
	private double _progress;
	private bool _closing;
	private bool _justOpened;
	private int _direction;
	private any _selectCallback;
	private bool _hasSelectCallback;

	public self _init_() {
		self.x = 0;
		self.y = 0;
		self.w = 180;
		self.h = 0;
		self.visible = false;
		self.theme = defaultUITheme;
		self.font = new Font();
		self._items = [];
		self._openPath = [];
		self._menuX = [];
		self._menuY = [];
		self._selected = [];
		self._hasSelection = false;
		self._nextId = 1;
		self._hoverId = -1;
		self._rowHeight = 28;
		self._padding = 6;
		self._progress = 0.0;
		self._closing = false;
		self._justOpened = false;
		self._direction = 1;
		self._hasSelectCallback = false;
	}

	public void setTheme(UITheme value) { self.theme = value; }
	public void setFont(Font value) { self.font = value; }

	public void setWidth(int value) {
		self.w = value < 100 ? 100 : value;
	}

	public void setRowHeight(int value) {
		self._rowHeight = value < 20 ? 20 : value;
	}

	/-
	1 = submenus open to the right (default), -1 = open to the left.
	-/
	public void setDirection(int value) {
		self._direction = value < 0 ? -1 : 1;
		self._recomputePositions();
	}

	public int getDirection() { return self._direction; }
	public bool isOpen() { return self.visible && !self._closing; }
	public bool hasSelection() { return self._hasSelection; }
	public List<string> getSelected() { return self._selected; }

	public List<string> takeSelected() {
		List<string> result = self._selected;
		self._selected = [];
		self._hasSelection = false;
		return result;
	}

	public void clearSelection() {
		self._selected = [];
		self._hasSelection = false;
	}

	public void onSelect(any callback) {
		self._selectCallback = callback;
		self._hasSelectCallback = true;
	}

	public void add(string label, bool() action) {
		self._addItem(-1, label, false, action);
	}

	public int addGroup(string label) {
		return self._addItem(-1, label, true, null);
	}

	public void addTo(int parentId, string label, bool() action) {
		self._addItem(parentId, label, false, action);
	}

	public int addGroupTo(int parentId, string label) {
		return self._addItem(parentId, label, true, null);
	}

	public void addSeparator() {
		int id = self._addItem(-1, "---", false, null);
		int index = self._find(id);
		if (index >= 0) self._items[index].enabled = false;
	}

	public int getItemCount() { return self._items.size(); }
	public int getIdAt(int index) {
		if (index < 0 || index >= self._items.size()) return -1;
		return self._items[index].id;
	}

	private int _addItem(int parentId, string label, bool isGroup, any action) {
		int depth = 0;
		if (parentId >= 0) {
			int pi = self._find(parentId);
			if (pi < 0) {
				raise ValueException("ContextMenu: parent item " + string(parentId) + " does not exist");
			}
			if (!self._items[pi].isGroup) {
				raise ValueException("ContextMenu: item " + string(parentId) + " is not a group");
			}
			depth = self._items[pi].depth + 1;
		}
		ContextMenuItem item = new ContextMenuItem(
			self._nextId, parentId, depth, label, isGroup, action);
		self._nextId = self._nextId + 1;
		self._items.add(item);
		return item.id;
	}

	private int _find(int id) {
		int i = 0;
		while (i < self._items.size()) {
			if (self._items[i].id == id) return i;
			i = i + 1;
		}
		return -1;
	}

	private List<int> _childrenOf(int parentId) {
		List<int> result = [];
		foreach (ContextMenuItem item; item in self._items) {
			if (item.parentId == parentId) result.add(item.id);
		}
		return result;
	}

	private int _rowOf(int id) {
		int idx = self._find(id);
		if (idx < 0) return 0;
		int parentId = self._items[idx].parentId;
		int row = 0;
		foreach (ContextMenuItem item; item in self._items) {
			if (item.parentId == parentId) {
				if (item.id == id) return row;
				row = row + 1;
			}
		}
		return row;
	}

	private int _menuHeight(int level) {
		int parentId = level == 0 ? -1 : self._openPath[level - 1];
		return self._padding * 2 + self._childrenOf(parentId).size() * self._rowHeight;
	}

	private void _recomputePositions() {
		self._menuX = [self.x];
		self._menuY = [self.y];
		self.h = self._menuHeight(0);
		int level = 0;
		while (level < self._openPath.size()) {
			int groupId = self._openPath[level];
			int row = self._rowOf(groupId);
			int px = self._menuX[level];
			int py = self._menuY[level];
			int parentRowY = py + self._padding + row * self._rowHeight;
			int nx = self._direction < 0 ? px - self.w - 2 : px + self.w + 2;
			self._menuX.add(nx);
			self._menuY.add(parentRowY);
			level = level + 1;
		}
	}

	private bool _insideMenu(int mx, int my, int level) {
		int x = self._menuX[level];
		int y = self._menuY[level];
		int hh = self._menuHeight(level);
		return mx >= x && mx <= x + self.w && my >= y && my <= y + hh;
	}

	private int _levelAt(int mx, int my) {
		int found = -1;
		int level = 0;
		while (level < self._menuX.size()) {
			if (self._insideMenu(mx, my, level)) found = level;
			level = level + 1;
		}
		return found;
	}

	private int _itemAtLevel(int level, int my) {
		if (level < 0) return -1;
		int parentId = level == 0 ? -1 : self._openPath[level - 1];
		List<int> kids = self._childrenOf(parentId);
		int row = (my - self._menuY[level] - self._padding) / self._rowHeight;
		if (row < 0 || row >= kids.size()) return -1;
		return kids[row];
	}

	private List<string> _pathOf(int itemId) {
		List<string> raw = [];
		int cur = itemId;
		while (cur != -1) {
			int idx = self._find(cur);
			if (idx < 0) break;
			raw.add(self._items[idx].label);
			cur = self._items[idx].parentId;
		}
		List<string> path = [];
		int i = raw.size() - 1;
		while (i >= 0) {
			path.add(raw[i]);
			i = i - 1;
		}
		return path;
	}

	private void _accept(int itemId) {
		List<string> path = self._pathOf(itemId);
		self._selected = path;
		self._hasSelection = true;
		if (self._hasSelectCallback) {
			any cb = self._selectCallback;
			cb(path);
		}
		self._closeAll();
	}

	public void openAt(int px, int py) {
		self.x = px;
		self.y = py;
		self.visible = true;
		self._closing = false;
		self._progress = 0.0;
		self._justOpened = true;
		self._hoverId = -1;
		self._openPath = [];
		self._recomputePositions();
	}

	public void openAtMouse(Window canvas) {
		self.openAt(mouseX(canvas), mouseY(canvas));
	}

	/-
	Convenience for the usual right-click binding. Call once per frame.
	右键绑定的便捷方法，每帧调用一次即可。
	-/
	public bool handleRightClick(Window canvas) {
		if (keyDown(MOUSE_RIGHT)) {
			if (self.visible) self.close();
			else self.openAtMouse(canvas);
			return true;
		}
		return false;
	}

	public void close() {
		self._closing = true;
	}

	public void closeImmediate() {
		self.visible = false;
		self._closing = false;
		self._progress = 0.0;
		self._openPath = [];
		self._hoverId = -1;
	}

	private void _closeAll() {
		self._closing = true;
	}

	public void update(Window canvas) {
		if (!self.visible && self._progress <= 0.0) return;

		if (self._closing) {
			self._progress = self._progress - 0.12;
			if (self._progress <= 0.0) {
				self._progress = 0.0;
				self.visible = false;
				self._closing = false;
				self._openPath = [];
			}
			return;
		}
		if (self._progress < 1.0) {
			self._progress = self._progress + 0.12;
			if (self._progress > 1.0) self._progress = 1.0;
		}

		int mx = mouseX(canvas);
		int my = mouseY(canvas);
		int level = self._levelAt(mx, my);
		int hoverId = self._itemAtLevel(level, my);
		self._hoverId = hoverId;

		bool right = keyDown(MOUSE_RIGHT);
		if (self._justOpened) {
			self._justOpened = false;
			right = false;
		}
		if (right && level < 0) {
			self.close();
			return;
		}

		if (keyDown(MOUSE_LEFT)) {
			if (level >= 0 && hoverId >= 0) {
				int idx = self._find(hoverId);
				if (idx < 0) return;
				ContextMenuItem item = self._items[idx];
				if (!item.enabled) return;

				if (item.isGroup) {
					// 截断到当前层级，再打开这个分组
					int keep = level;
					List<int> next = [];
					int i = 0;
					while (i < self._openPath.size() && i < keep) {
						next.add(self._openPath[i]);
						i = i + 1;
					}
					next.add(item.id);
					self._openPath = next;
					self._recomputePositions();
				} else {
					any cb = item.action;
					bool accepted = bool(cb());
					if (accepted) self._accept(item.id);
				}
			} else {
				self.close();
			}
		}
	}

	private void _drawMenu(Window canvas, int level, int alpha, int offset) {
		int x = self._menuX[level];
		int y = self._menuY[level] - offset;
		int hh = self._menuHeight(level);
		int parentId = level == 0 ? -1 : self._openPath[level - 1];
		List<int> kids = self._childrenOf(parentId);

		Color bg = RGBA(self.theme.normalBg.r, self.theme.normalBg.g,
		                self.theme.normalBg.b, alpha);
		Color border = RGBA(self.theme.borderColor.r, self.theme.borderColor.g,
		                    self.theme.borderColor.b, alpha);
		Color shadow = RGBA(0, 0, 0, (int)(alpha * 0.25));

		Draw.roundRect(canvas, x + 2, y + 2, self.w, hh, 6, shadow, true);
		Draw.roundRect(canvas, x, y, self.w, hh, 6, bg, true);
		Draw.roundRect(canvas, x, y, self.w, hh, 6, border, false);

		int i = 0;
		while (i < kids.size()) {
			int idx = self._find(kids[i]);
			if (idx < 0) break;
			ContextMenuItem item = self._items[idx];
			int rowY = y + self._padding + i * self._rowHeight;
			bool hovered = !self._closing && item.enabled && self._hoverId == item.id;

			if (hovered) {
				Color hover = RGBA(self.theme.hoverBg.r, self.theme.hoverBg.g,
				                   self.theme.hoverBg.b, alpha);
				Draw.roundRect(canvas, x + 3, rowY, self.w - 6,
				               self._rowHeight, 4, hover, true);
			}

			if (item.enabled) {
				Color textColor = RGBA(self.theme.textColor.r, self.theme.textColor.g,
				                       self.theme.textColor.b, alpha);
				Draw.text(canvas, item.label, x + 12, rowY + 6, textColor, self.font);
				if (item.isGroup) {
					string arrow = self._direction < 0 ? "<" : ">";
					Draw.text(canvas, arrow, x + self.w - 20, rowY + 6, textColor, self.font);
				}
			} else {
				Color sep = RGBA(self.theme.borderColor.r, self.theme.borderColor.g,
				                 self.theme.borderColor.b, alpha);
				Draw.line(canvas, x + 8, rowY + self._rowHeight / 2,
				          x + self.w - 8, rowY + self._rowHeight / 2, sep, 1);
			}
			i = i + 1;
		}
	}

	public void draw(Window canvas) {
		if (!self.visible && self._progress <= 0.0) return;
		self._recomputePositions();

		int alpha = (int)(self._progress * 255.0);
		if (alpha < 0) alpha = 0;
		if (alpha > 255) alpha = 255;
		int offset = (int)((1.0 - self._progress) * 6.0);

		int level = 0;
		while (level < self._menuX.size()) {
			self._drawMenu(canvas, level, alpha, offset);
			level = level + 1;
		}
	}
}


class UIManager {
	private List<void(Window)> _draws;
	private List<void(Window)> _updates;
	private List<void(int, int)> _positions;

	public self _init_() {
		self._draws = []; self._updates = []; self._positions = [];
	}

	public void add(ref Button item) {
		self._draws.add(void(Window w) => ref { item.draw(w); });
		self._updates.add(void(Window w) => ref { item.update(w); });
		self._positions.add(void(int x, int y) => ref { item.setPosition(x, y); });
	}
	public void add(ref Select item) {
		self._draws.add(void(Window w) => ref { item.draw(w); });
		self._updates.add(void(Window w) => ref { item.update(w); });
		self._positions.add(void(int x, int y) => ref { item.setPosition(x, y); });
	}
	public void add(ref Input item) {
		self._draws.add(void(Window w) => ref { item.draw(w); });
		self._updates.add(void(Window w) => ref { item.update(w); });
		self._positions.add(void(int x, int y) => ref { item.setPosition(x, y); });
	}
	public void add(ref Checkbox item) {
		self._draws.add(void(Window w) => ref { item.draw(w); });
		self._updates.add(void(Window w) => ref { item.update(w); });
		self._positions.add(void(int x, int y) => ref { item.setPosition(x, y); });
	}
	public void add(ref Label item) {
		self._draws.add(void(Window w) => ref { item.draw(w); });
		self._updates.add(void(Window w) => ref { item.update(w); });
		self._positions.add(void(int x, int y) => ref { item.setPosition(x, y); });
	}
	public void add(ref ProgressBar item) {
		self._draws.add(void(Window w) => ref { item.draw(w); });
		self._updates.add(void(Window w) => ref { item.update(w); });
		self._positions.add(void(int x, int y) => ref { item.setPosition(x, y); });
	}
	public void add(ref Slider item) {
		self._draws.add(void(Window w) => ref { item.draw(w); });
		self._updates.add(void(Window w) => ref { item.update(w); });
		self._positions.add(void(int x, int y) => ref { item.setPosition(x, y); });
	}
	public void add(ref Switch item) {
		self._draws.add(void(Window w) => ref { item.draw(w); });
		self._updates.add(void(Window w) => ref { item.update(w); });
		self._positions.add(void(int x, int y) => ref { item.setPosition(x, y); });
	}
	public void add(ref ListBox item) {
		self._draws.add(void(Window w) => ref { item.draw(w); });
		self._updates.add(void(Window w) => ref { item.update(w); });
		self._positions.add(void(int x, int y) => ref { item.setPosition(x, y); });
	}
	public void add(ref Panel item) {
		self._draws.add(void(Window w) => ref { item.draw(w); });
		self._updates.add(void(Window w) => ref { item.update(w); });
		self._positions.add(void(int x, int y) => ref { item.setPosition(x, y); });
	}
	public void add(ref ColorPicker item) {
		self._draws.add(void(Window w) => ref { item.draw(w); });
		self._updates.add(void(Window w) => ref { item.update(w); });
		self._positions.add(void(int x, int y) => ref { item.setPosition(x, y); });
	}
	public void add(ref ContextMenu item) {
		self._draws.add(void(Window w) => ref { item.draw(w); });
		self._updates.add(void(Window w) => ref { item.update(w); });
	}

	public void draw(Window canvas) { for (int i = 0; i < self._draws.size(); i++) self._draws[i](canvas); }
	public void update(Window canvas) { for (int i = 0; i < self._updates.size(); i++) self._updates[i](canvas); }
	public void setPosition(int index, int x, int y) {
		if (index >= 0 && index < self._positions.size()) self._positions[index](x, y);
	}
	public int count() { return self._draws.size(); }
}
