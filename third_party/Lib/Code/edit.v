/-
## edit (module)
Small reusable validators for checking user input. Each one throws a
ValueException with a friendly message when a value is out of range, null,
too long, too short, or not in the allowed list ✨

一组小巧的输入校验器。值越界、为空、太长、太短或不在允许范围时，
会抛出带友好信息的 ValueException。
-/
using Code;

/-
Base tag class for every validator here. It stores nothing; it just marks a
class as part of the edit family.

本模块所有校验器的基类。它不存任何数据，只用来标记某个类属于 edit 家族。
-/
class IDE {}

/-
Validator that keeps a number inside a range.

把数字限制在一个区间内的校验器。
-/
class Range(IDE) {
    /-
    Set up a range check for one number.
    Args:
     - number (int): the value to check
     - minNumber (int): smallest allowed value, inclusive
     - maxNumber (int): largest allowed value, inclusive
    Raises:
     - ValueException: when number is outside the range

    为一个数字建立区间校验。
    参数：
     - number (int)：待检查的值
     - minNumber (int)：允许的最小值（包含）
     - maxNumber (int)：允许的最大值（包含）
    异常：
     - ValueException：number 超出区间时抛出
    -/
    self _init_(int number, int minNumber, int maxNumber) {
        if (number < minNumber || number > maxNumber) {
            raise ValueException((string)number + " is greater than " + (string)maxNumber + " or less than " + (string)minNumber);
        }
    }
}

/-
Validator that rejects null strings.

拒绝 null 字符串的校验器。
-/
class NonNull(IDE) {
    /-
    Set up a not-null check for one string.
    Args:
     - text (string): the string to check
    Raises:
     - ValueException: when text is null

    为一个字符串建立非空校验。
    参数：
     - text (string)：待检查的字符串
    异常：
     - ValueException：text 为 null 时抛出
    -/
    self _init_(string text) {
        if (text is null) { raise ValueException("'" + text + "'" + " is null!"); }
    }
}

/-
Validator that rejects strings longer than a limit.

拒绝超长字符串的校验器。
-/
class MaxSize(IDE) {
    /-
    Set up a maximum-length check for one string.
    Args:
     - text (string): the string to measure
     - maxNumber (int): the longest allowed length
    Raises:
     - ValueException: when the text is longer than maxNumber

    为一个字符串建立最大长度校验。
    参数：
     - text (string)：待测量的字符串
     - maxNumber (int)：允许的最大长度
    异常：
     - ValueException：text 超过 maxNumber 时抛出
    -/
    self _init_(string text, int maxNumber) {
        if (text.size() > maxNumber) { raise ValueException(text + " is greater than " + (string)maxNumber); }
    }
}

/-
Validator that rejects strings shorter than a limit.

拒绝过短字符串的校验器。
-/
class MinSize(IDE) {
    /-
    Set up a minimum-length check for one string.
    Args:
     - text (string): the string to measure
     - minNumber (int): the shortest allowed length
    Raises:
     - ValueException: when the text is shorter than minNumber

    为一个字符串建立最小长度校验。
    参数：
     - text (string)：待测量的字符串
     - minNumber (int)：允许的最小长度
    异常：
     - ValueException：text 短于 minNumber 时抛出
    -/
    self _init_(string text, int minNumber) {
        if (text.size() < minNumber) { raise ValueException(text + " is greater than " + (string)minNumber); }
    }
}

/-
Validator that passes only when the value matches one of the given options.

只有当值等于给定选项之一时才通过的校验器。
-/
class Equal(IDE) {
    /-
    Compare a string against a list of allowed texts.
    Args:
     - text (string): the string to check
     - goalTexts (*string): the allowed texts
    Raises:
     - ValueException: when text matches none of goalTexts

    把字符串和一组允许的文本做比较。
    参数：
     - text (string)：待检查的字符串
     - goalTexts (*string)：允许的文本
    异常：
     - ValueException：text 和 goalTexts 都不相等时抛出
    -/
    self _init_(string text, *string goalTexts) {
        string goalList = "";
        foreach (string goalText; goalText in goalTexts) {
            if (text == goalText) { return; }        // 匹配到 → 直接通过
            if (goalList != "") { goalList = goalList + ", "; }
            goalList = goalList + "\"" + goalText + "\"";
        }
        raise ValueException(text + " is not any of: " + goalList);
    }

    /-
    Compare an int64 against a list of allowed numbers.
    Args:
     - num (int64): the number to check
     - goalNums (*int64): the allowed numbers
    Raises:
     - ValueException: when num matches none of goalNums

    把 int64 和一组允许的数字做比较。
    参数：
     - num (int64)：待检查的数字
     - goalNums (*int64)：允许的数字
    异常：
     - ValueException：num 和 goalNums 都不相等时抛出
    -/
    self _init_(int64 num, *int64 goalNums) {
        string goalList = "";
        foreach (int64 goalNum; goalNum in goalNums) {
            if (num == goalNum) { return; }
            if (goalList != "") { goalList = goalList + ", "; }
            goalList = goalList + (string)goalNum;
        }
        raise ValueException((string)num + " is not any of: " + goalList);
    }

    /-
    Compare an int against a list of allowed numbers.
    This exact overload avoids C++ ambiguity between the int64 and double
    overloads when an int variable is validated after assigning an integer literal.
    把 int 和一组允许的数字做比较。这个精确重载避免 int 变量重新赋值时
    int64 与 double 重载之间的 C++ 二义性。
    -/
    self _init_(int num, *int64 goalNums) {
        string goalList = "";
        foreach (int64 goalNum; goalNum in goalNums) {
            if ((int64)num == goalNum) { return; }
            if (goalList != "") { goalList = goalList + ", "; }
            goalList = goalList + (string)goalNum;
        }
        raise ValueException((string)num + " is not any of: " + goalList);
    }

    /-
    Compare a double against a list of allowed numbers.
    Args:
     - num (double): the number to check
     - goalNums (*double): the allowed numbers
    Raises:
     - ValueException: when num matches none of goalNums

    把 double 和一组允许的数字做比较。
    参数：
     - num (double)：待检查的数字
     - goalNums (*double)：允许的数字
    异常：
     - ValueException：num 和 goalNums 都不相等时抛出
    -/
    self _init_(double num, *double goalNums) {
        string goalList = "";
        foreach (double goalNum; goalNum in goalNums) {
            if (num == goalNum) { return; }
            if (goalList != "") { goalList = goalList + ", "; }
            goalList = goalList + (string)goalNum;
        }
        raise ValueException((string)num + " is not any of: " + goalList);
    }
}

/-
Placeholder validator that always passes. It is handy for marking a field as
literal text in a schema.
Args:
 - text (string): the literal text
 - IDETexts (*string): extra literal candidates

占位校验器，永远通过；适合在 schema 里把字段标记为原样文本。
参数：
 - text (string)：原样文本
 - IDETexts (*string)：其它候选文本
-/
class Literal(IDE) { self _init_(string text, *string IDETexts) {} }
/-
Placeholder validator for a typed argument table; it accepts anything and
checks nothing.
Args:
 - variable (T): the value being validated
 - arguments (*Dict<string, string>): named arguments attached to it

带类型的参数表占位校验器；接受任何输入，不做检查。
参数：
 - variable (T)：待校验的值
 - arguments (*Dict<string, string>)：附带的具名参数
-/
template <typename T>
class LiteralArguments(IDE) { self _init_(T variable, *Dict<string, string> arguments) { } }

