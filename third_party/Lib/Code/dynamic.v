/-
## dynamic (module)
Arbitrary-precision numbers for when int and double are just not big enough.
DynamicInt stores digits in base 10000, DynamicDouble keeps a scaled
DynamicInt, and the usual + - * / < operators simply work ✨

当 int 和 double 不够大时用的任意精度数字。
DynamicInt 用 10000 进制存数字，DynamicDouble 存一个带小数位的 DynamicInt，
+ - * / < 这些运算照常使用。
-/
using Code;

/-
An integer of any size, stored as base-10000 chunks with a sign flag.

任意大小的整数，用 10000 进制的分组加一个符号标记来存储。
-/
class DynamicInt {
    /-
    Dynamic storage for int types, using base-10000 to improve performance.

    用于整数类型的动态存储，使用 10000 进制以提升性能。
    -/
    public List<int> digits;
    public bool isNegative;
    
    /-
    Create a zero value.

    创建一个零值。
    -/
    self _init_() {
        self.digits = [];
        self.isNegative = false;
    }

    /-
    Create a value from a built-in int.
    Args:
     - val (int): the starting number

    用内置 int 创建一个值。
    参数：
     - val (int)：起始数字
    -/
    self _init_(int val) {
        self.digits = [];
        self.isNegative = false;
        if (val == 0) {
            self.digits.add(0);
            return;
        }
        if (val < 0) {
            self.isNegative = true;
            val = -val;
        }
        while (val > 0) {
            self.digits.add(val % 10000);
            val = val / 10000;
        }
    }

    /-
    Create a value by reading a decimal string.
    Args:
     - s (string): the number as text; a leading minus sign is fine

    通过读取十进制字符串创建一个值。
    参数：
     - s (string)：文本形式的数字，前面带负号也可以
    -/
    self _init_(string s) {
        self.digits = [];
        self.isNegative = false;
        if (s.size() == 0) {
            raise ValueException("dynamic: empty integer string");
        }
        int start = 0;
        if (s[0] == '-' || s[0] == '+') {
            self.isNegative = (s[0] == '-');
            start = 1;
        }
        if (start >= s.size()) {
            raise ValueException("dynamic: integer string has no digits");
        }
        int check = start;
        while (check < s.size()) {
            char c = (char)s.byteAt(check);
            if (c < '0' || c > '9') {
                raise ValueException("dynamic: invalid integer string '" + s + "'");
            }
            check = check + 1;
        }
        int i = s.size() - 1;
        while (i >= start) {
            int chunkValue = 0;
            int multiplier = 1;
            for (int j = 0; j < 4 && i >= start; j++) {
                int digit = s.byteAt(i) - 48;
                chunkValue = chunkValue + digit * multiplier;
                multiplier = multiplier * 10;
                i--;
            }
            self.digits.add(chunkValue);
        }
        self._trim_();
        if (self.digits.size() == 1 && self.digits[0] == 0) { self.isNegative = false; }
    }

    void _new_(int val) {
        self._init_(val);
    }

    void _new_(string s) {
        self._init_(s);
    }

    void _trim_() {
        while (self.digits.size() > 1 && self.digits[self.digits.size() - 1] == 0) {
            self.digits.remove(self.digits.size() - 1);
        }
    }

    /-
    Turn the value into a readable decimal string.
    Returns:
     - string: the number as text

    把值转成可读的十进制字符串。
    返回：
     - string：文本形式的数字
    -/
    string _string_() {
        if (self.digits.size() == 0) return "0";
        string res = "";
        if (self.isNegative) res = "-";
        
        res = res + $"{self.digits[self.digits.size() - 1]}";
        
        for (int i = self.digits.size() - 2; i >= 0; i--) {
            string chunk = $"{self.digits[i]}";
            while (chunk.size() < 4) {
                chunk = "0" + chunk;
            }
            res = res + chunk;
        }
        return res;
    }

    /-
    Add another value to this one and return a new value.
    Args:
     - rhs (DynamicInt): the value to add
    Returns:
     - DynamicInt: the sum

    和另一个值相加，返回新值。
    参数：
     - rhs (DynamicInt)：要加上的值
    返回：
     - DynamicInt：和
    -/
    DynamicInt _add_(DynamicInt rhs) {
        if (self.isNegative && !rhs.isNegative) {
            DynamicInt temp = rhs;
            temp.isNegative = true;
            return self._sub_(temp);
        }
        if (!self.isNegative && rhs.isNegative) {
            DynamicInt temp = self;
            temp.isNegative = true;
            return rhs._sub_(temp);
        }

        DynamicInt result = new DynamicInt();
        result.isNegative = self.isNegative;
        
        int carry = 0;
        int maxLen = self.digits.size();
        if (rhs.digits.size() > maxLen) maxLen = rhs.digits.size();

        for (int i = 0; i < maxLen; i++) {
            int d1 = 0;
            int d2 = 0;
            if (i < self.digits.size()) d1 = self.digits[i];
            if (i < rhs.digits.size()) d2 = rhs.digits[i];

            int sum = d1 + d2 + carry;
            result.digits.add(sum % 10000);
            carry = sum / 10000;
        }
        if (carry > 0) result.digits.add(carry);
        return result;
    }

    /-
    Subtract another value and return a new value.
    Args:
     - rhs (DynamicInt): the value to subtract
    Returns:
     - DynamicInt: the difference

    减去另一个值，返回新值。
    参数：
     - rhs (DynamicInt)：要减去的值
    返回：
     - DynamicInt：差
    -/
    DynamicInt _sub_(DynamicInt rhs) {
        if (self.isNegative && !rhs.isNegative) {
            DynamicInt temp = rhs;
            temp.isNegative = true;
            return self._add_(temp);
        }
        if (!self.isNegative && rhs.isNegative) {
            DynamicInt temp = rhs;
            temp.isNegative = false;
            return self._add_(temp);
        }

        bool selfIsBigger = self._abs_greater_(rhs);
        DynamicInt result = new DynamicInt();
        
        if (!selfIsBigger && !self.isNegative) result.isNegative = true;
        if (!selfIsBigger && self.isNegative) result.isNegative = false;

        int borrow = 0;
        int maxLen = self.digits.size();
        if (rhs.digits.size() > maxLen) maxLen = rhs.digits.size();

        for (int i = 0; i < maxLen; i++) {
            int d1 = 0;
            int d2 = 0;
            if (i < self.digits.size()) d1 = self.digits[i];
            if (i < rhs.digits.size()) d2 = rhs.digits[i];

            if (selfIsBigger) {
                d1 = d1 - d2 - borrow;
                if (d1 < 0) { d1 = d1 + 10000; borrow = 1; }
                else { borrow = 0; }
                result.digits.add(d1);
            } else {
                d2 = d2 - d1 - borrow;
                if (d2 < 0) { d2 = d2 + 10000; borrow = 1; }
                else { borrow = 0; }
                result.digits.add(d2);
            }
        }
        result._trim_();
        return result;
    }

    /-
    Multiply by another value and return a new value.
    Args:
     - rhs (DynamicInt): the value to multiply by
    Returns:
     - DynamicInt: the product

    和另一个值相乘，返回新值。
    参数：
     - rhs (DynamicInt)：要乘上的值
    返回：
     - DynamicInt：积
    -/
    DynamicInt _mul_(DynamicInt rhs) {
        DynamicInt result = new DynamicInt();
        int maxLen = self.digits.size() + rhs.digits.size();
        for (int i = 0; i < maxLen; i++) {
            result.digits.add(0);
        }

        for (int i = 0; i < self.digits.size(); i++) {
            int64 carry = 0;
            for (int j = 0; j < rhs.digits.size(); j++) {
                int p1 = i + j;
                int64 sum = self.digits[i] * rhs.digits[j] + result.digits[p1] + carry;
                result.digits[p1] = (int)(sum % 10000);
                carry = sum / 10000;
            }
            int k = i + rhs.digits.size();
            while (carry > 0) {
                int64 sum = result.digits[k] + carry;
                result.digits[k] = (int)(sum % 10000);
                carry = sum / 10000;
                k++;
            }
        }
        
        result.isNegative = (self.isNegative != rhs.isNegative);
        result._trim_();
        return result;
    }

    /-
    Divide by another value and return the quotient.
    Args:
     - rhs (DynamicInt): the divisor
    Returns:
     - DynamicInt: the quotient
    Raises:
     - ZeroDivisionException: when rhs is zero

    除以另一个值，返回商。
    参数：
     - rhs (DynamicInt)：除数
    返回：
     - DynamicInt：商
    异常：
     - ZeroDivisionException：rhs 为零时抛出
    -/
    DynamicInt _div_(DynamicInt rhs) {
        if (rhs.digits.size() == 1 && rhs.digits[0] == 0) {
            raise ZeroDivisionException("Division by zero");
        }
        
        DynamicInt a = self; a.isNegative = false;
        DynamicInt b = rhs; b.isNegative = false;
        bool resNeg = (self.isNegative != rhs.isNegative);
        
        if (a < b) return new DynamicInt(0);
        
        DynamicInt res = new DynamicInt();
        DynamicInt rem = new DynamicInt(0);
        
        for (int i = a.digits.size() - 1; i >= 0; i--) {
            rem = rem * new DynamicInt(10000);
            rem = rem + new DynamicInt(a.digits[i]);
            
            int q = 0;
            int low = 0, high = 9999;
            while (low <= high) {
                int mid = (low + high) / 2;
                DynamicInt bm = b * new DynamicInt(mid);
                if (!(rem < bm)) {
                    q = mid;
                    low = mid + 1;
                } else {
                    high = mid - 1;
                }
            }
            
            res.digits.add(q);
            if (q > 0) {
                rem = rem - (b * new DynamicInt(q));
            }
        }
        
        List<int> rev;
        for (int i = res.digits.size() - 1; i >= 0; i--) {
            rev.add(res.digits[i]);
        }
        res.digits = rev;
        res._trim_();
        if (res.digits.size() > 1 || res.digits[0] != 0) {
            res.isNegative = resNeg;
        }
        return res;
    }

    /-
    Take the remainder after dividing by another value.
    Args:
     - rhs (DynamicInt): the divisor
    Returns:
     - DynamicInt: the remainder
    Raises:
     - ZeroDivisionException: when rhs is zero

    除以另一个值后取余数。
    参数：
     - rhs (DynamicInt)：除数
    返回：
     - DynamicInt：余数
    异常：
     - ZeroDivisionException：rhs 为零时抛出
    -/
    DynamicInt _mod_(DynamicInt rhs) {
        if (rhs.digits.size() == 1 && rhs.digits[0] == 0) {
            raise ZeroDivisionException("Modulo by zero");
        }
        DynamicInt a = self; a.isNegative = false;
        DynamicInt b = rhs; b.isNegative = false;
        if (a < b) {
            return self;
        }
        DynamicInt rem = new DynamicInt(0);
        for (int i = a.digits.size() - 1; i >= 0; i--) {
            rem = rem * new DynamicInt(10000);
            rem = rem + new DynamicInt(a.digits[i]);
            int q = 0;
            int low = 0, high = 9999;
            while (low <= high) {
                int mid = (low + high) / 2;
                DynamicInt bm = b * new DynamicInt(mid);
                if (!(rem < bm)) {
                    q = mid;
                    low = mid + 1;
                } else {
                    high = mid - 1;
                }
            }
            if (q > 0) {
                rem = rem - (b * new DynamicInt(q));
            }
        }
        rem.isNegative = self.isNegative;
        return rem;
    }
    
    bool _abs_greater_(DynamicInt rhs) {
        self._trim_();
        rhs._trim_();
        if (self.digits.size() > rhs.digits.size()) return true;
        if (self.digits.size() < rhs.digits.size()) return false;
        
        for (int i = self.digits.size() - 1; i >= 0; i--) {
            if (self.digits[i] > rhs.digits[i]) return true;
            if (self.digits[i] < rhs.digits[i]) return false;
        }
        return false;
    }

    /-
    Compare two values with `<`.
    Note: for non-negative numbers, a < b is the same as |b| > |a|.
    Args:
     - rhs (DynamicInt): the value to compare against
    Returns:
     - bool: true when this value is the smaller one

    用 `<` 比较两个值。
    备注：对非负数来说，a < b 等价于 |b| > |a|。
    参数：
     - rhs (DynamicInt)：要比较的值
    返回：
     - bool：本值更小时返回 true
    -/
    bool _lt_(DynamicInt rhs) {
        if (self.isNegative && !rhs.isNegative) return true;
        if (!self.isNegative && rhs.isNegative) return false;
        if (self.isNegative) {
            return self._abs_greater_(rhs); 
        }
        return rhs._abs_greater_(self); 
    }

    /-
    Compare two values for numeric equality.
    Returns:
     - bool: true when both values represent the same number

    按数值比较两个值是否相等。
    返回：
     - bool：两个值表示同一个数时返回 true
    -/
    bool _equalsValue_(DynamicInt rhs) {
        self._trim_();
        rhs._trim_();
        bool leftZero = self.digits.size() == 0 ||
                        (self.digits.size() == 1 && self.digits[0] == 0);
        bool rightZero = rhs.digits.size() == 0 ||
                         (rhs.digits.size() == 1 && rhs.digits[0] == 0);
        if (leftZero || rightZero) return leftZero && rightZero;
        if (self.isNegative != rhs.isNegative) return false;
        if (self.digits.size() != rhs.digits.size()) return false;
        for (int i = 0; i < self.digits.size(); i++) {
            if (self.digits[i] != rhs.digits[i]) return false;
        }
        return true;
    }

    bool _eq_(DynamicInt rhs) {
        return self._equalsValue_(rhs);
    }
}

/-
A decimal number built on DynamicInt, with a scale that counts the digits
after the point.

基于 DynamicInt 的十进制数，用 scale 记录小数点后的位数。
-/
class DynamicDouble {
    /-
    Dynamic storage for double types, using base-10000 to improve performance.

    用于浮点类型的动态存储，使用 10000 进制以提升性能。
    -/
    public DynamicInt val;
    public int scale;

    /-
    Create a zero value.

    创建一个零值。
    -/
    self _init_() {
        self.val = new DynamicInt();
        self.scale = 0;
    }

    /-
    Create a value by reading a decimal string such as "3.14".
    Args:
     - s (string): the number as text

    通过读取 "3.14" 这样的十进制字符串创建一个值。
    参数：
     - s (string)：文本形式的数字
    -/
    self _init_(string s) {
        self.val = new DynamicInt();
        self.scale = 0;
        int n = s.size();
        if (n == 0) { raise ValueException("dynamic: empty decimal string"); }
        int i = 0;
        bool neg = false;
        if (s[i] == '-' || s[i] == '+') {
            neg = (s[i] == '-');
            i = i + 1;
        }
        string intDigits = "";
        while (i < n && s[i] >= '0' && s[i] <= '9') {
            intDigits = intDigits + s[i];
            i = i + 1;
        }
        string fracDigits = "";
        if (i < n && s[i] == '.') {
            i = i + 1;
            while (i < n && s[i] >= '0' && s[i] <= '9') {
                fracDigits = fracDigits + s[i];
                i = i + 1;
            }
            if (i < n && s[i] == '.') {
                raise ValueException("dynamic: multiple decimal points in '" + s + "'");
            }
        }
        if (intDigits.size() == 0 && fracDigits.size() == 0) {
            raise ValueException("dynamic: decimal string has no digits");
        }
        int exponent = 0;
        int expSign = 1;
        if (i < n && (s[i] == 'e' || s[i] == 'E')) {
            i = i + 1;
            if (i < n && (s[i] == '+' || s[i] == '-')) {
                if (s[i] == '-') { expSign = -1; }
                i = i + 1;
            }
            int expDigits = 0;
            while (i < n && s[i] >= '0' && s[i] <= '9') {
                int d = int(s.byteAt(i)) - 48;
                if (exponent > 100000) {
                    raise ValueException("dynamic: exponent too large in '" + s + "'");
                }
                exponent = exponent * 10 + d;
                expDigits = expDigits + 1;
                i = i + 1;
            }
            if (expDigits == 0) { raise ValueException("dynamic: missing exponent digits in '" + s + "'"); }
        }
        if (i != n) {
            raise ValueException("dynamic: invalid decimal string '" + s + "'");
        }
        string digits = intDigits + fracDigits;
        int scale = fracDigits.size() - expSign * exponent;
        if (scale < 0) {
            int zeros = -scale;
            if (zeros > 100000) { raise ValueException("dynamic: exponent too large in '" + s + "'"); }
            int z = 0;
            while (z < zeros) { digits = digits + "0"; z = z + 1; }
            scale = 0;
        }
        self.scale = scale;
        string signedDigits = digits;
        if (neg) { signedDigits = "-" + signedDigits; }
        self.val = new DynamicInt(signedDigits);
    }

    void _new_(string s) {
        self._init_(s);
    }

    List<DynamicInt> _align_(DynamicDouble rhs) {
        DynamicInt v1 = self.val;
        DynamicInt v2 = rhs.val;
        int maxScale = self.scale;
        if (rhs.scale > maxScale) maxScale = rhs.scale;

        for (int i = self.scale; i < maxScale; i++) {
            v1 = v1 * new DynamicInt(10);
        }
        for (int i = rhs.scale; i < maxScale; i++) {
            v2 = v2 * new DynamicInt(10);
        }
        return [v1, v2];
    }

    /-
    Turn the value into a readable decimal string, joining the integer and
    fraction parts and dropping leading zeros.
    Returns:
     - string: the number as text

    把值转成可读的十进制字符串，正确拼接整数和小数部分，并去掉前导 0。
    返回：
     - string：文本形式的数字
    -/
    string _string_() {
        string s = $"{self.val}";
        if (self.scale == 0) return s;
        
        bool neg = false;
        if (s[0] == '-') {
            neg = true;
            s = s.substr(1);
        }
        
        while (s.size() <= self.scale) {
            s = "0" + s;
        }
        
        int dotPos = s.size() - self.scale;
        string intPart = s.substr(0, dotPos);
        string fracPart = s.substr(dotPos);
        
        while (fracPart.size() > 1 && fracPart[fracPart.size() - 1] == '0') {
            fracPart = fracPart.substr(0, fracPart.size() - 1);
        }
        
        // 去掉整数部分的前导 0
        while (intPart.size() > 1 && intPart[0] == '0') {
            intPart = intPart.substr(1);
        }
        
        string res = intPart;
        if (fracPart != "0" && fracPart != "") {
            res = res + "." + fracPart;
        }
        
        if (neg) res = "-" + res;
        return res;
    }

    /-
    Add another value and return a new value.
    Args:
     - rhs (DynamicDouble): the value to add
    Returns:
     - DynamicDouble: the sum

    和另一个值相加，返回新值。
    参数：
     - rhs (DynamicDouble)：要加上的值
    返回：
     - DynamicDouble：和
    -/
    DynamicDouble _add_(DynamicDouble rhs) {
        List<DynamicInt> aligned = self._align_(rhs);
        DynamicDouble res = new DynamicDouble();
        res.val = aligned[0] + aligned[1];
        
        int maxScale = self.scale;
        if (rhs.scale > maxScale) maxScale = rhs.scale;
        res.scale = maxScale;
        res._trim_();
        return res;
    }

    /-
    Subtract another value and return a new value.
    Args:
     - rhs (DynamicDouble): the value to subtract
    Returns:
     - DynamicDouble: the difference

    减去另一个值，返回新值。
    参数：
     - rhs (DynamicDouble)：要减去的值
    返回：
     - DynamicDouble：差
    -/
    DynamicDouble _sub_(DynamicDouble rhs) {
        List<DynamicInt> aligned = self._align_(rhs);
        DynamicDouble res = new DynamicDouble();
        res.val = aligned[0] - aligned[1];
        
        int maxScale = self.scale;
        if (rhs.scale > maxScale) maxScale = rhs.scale;
        res.scale = maxScale;
        res._trim_();
        return res;
    }
    
    /-
    Multiply by another value and return a new value.
    Args:
     - rhs (DynamicDouble): the value to multiply by
    Returns:
     - DynamicDouble: the product

    和另一个值相乘，返回新值。
    参数：
     - rhs (DynamicDouble)：要乘上的值
    返回：
     - DynamicDouble：积
    -/
    DynamicDouble _mul_(DynamicDouble rhs) {
        DynamicDouble res = new DynamicDouble();
        res.val = self.val * rhs.val;
        res.scale = self.scale + rhs.scale;
        res._trim_();
        return res;
    }
    
    /-
    Divide by another value, keeping 20 digits after the point.
    Args:
     - rhs (DynamicDouble): the divisor
    Returns:
     - DynamicDouble: the quotient
    Raises:
     - ZeroDivisionException: when rhs is zero

    除以另一个值，保留小数点后 20 位。
    参数：
     - rhs (DynamicDouble)：除数
    返回：
     - DynamicDouble：商
    异常：
     - ZeroDivisionException：rhs 为零时抛出
    -/
    DynamicDouble _div_(DynamicDouble rhs) {
        DynamicInt A = self.val;
        DynamicInt B = rhs.val;
        if (B.digits.size() == 1 && B.digits[0] == 0) {
            raise ZeroDivisionException("Division by zero");
        }
        
        int P = 20; 
        int exponent = P + rhs.scale - self.scale;
        
        if (exponent > 0) {
            DynamicInt multiplier = new DynamicInt(1);
            for (int i = 0; i < exponent; i++) multiplier = multiplier * new DynamicInt(10);
            A = A * multiplier;
        } else if (exponent < 0) {
            DynamicInt multiplier = new DynamicInt(1);
            for (int i = 0; i < -exponent; i++) multiplier = multiplier * new DynamicInt(10);
            B = B * multiplier;
        }
        
        DynamicDouble res = new DynamicDouble();
        res.val = A / B;
        res.scale = P;
        res._trim_();
        return res;
    }

    void _trim_() {
        while (self.scale > 0) {
            if (self.val.digits.size() > 0 && self.val.digits[0] == 0) {
                DynamicInt div10 = new DynamicInt(10);
                self.val = self.val / div10;
                self.scale = self.scale - 1;
            } else {
                break;
            }
        }
        if (self.val.digits.size() == 1 && self.val.digits[0] == 0) {
            self.scale = 0;
        }
    }
    
    /-
    Compare two values with `<` after lining up their scales.
    Args:
     - rhs (DynamicDouble): the value to compare against
    Returns:
     - bool: true when this value is the smaller one

    对齐小数位后，用 `<` 比较两个值。
    参数：
     - rhs (DynamicDouble)：要比较的值
    返回：
     - bool：本值更小时返回 true
    -/
    bool _lt_(DynamicDouble rhs) {
        List<DynamicInt> aligned = self._align_(rhs);
        return aligned[0] < aligned[1];
    }

    /-
    Compare two aligned values for numeric equality.
    Returns:
     - bool: true when both values represent the same number

    对齐小数位后按数值判断两个值是否相等。
    返回：
     - bool：两个值表示同一个数时返回 true
    -/
    bool _equalsValue_(DynamicDouble rhs) {
        List<DynamicInt> aligned = self._align_(rhs);
        return aligned[0]._equalsValue_(aligned[1]);
    }

    bool _eq_(DynamicDouble rhs) {
        return self._equalsValue_(rhs);
    }
}