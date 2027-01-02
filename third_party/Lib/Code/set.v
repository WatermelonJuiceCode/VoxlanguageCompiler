/-
## Set (module)
A type-safe generic set written entirely in Vox.

Set<int> / Set<string> / Set<any> are supported. Membership uses a
string-keyed Dict index, so contains/add are O(1) average.

```vox
using Code;
using Code.set.*;

Set<int> ids;
ids.add(1);
ids.add(2);
ids.add(2);

Debug.log(ids.contains(2));  // true
Debug.log(ids.size());       // 2
```
-/

using Code;

template <typename T>
class Set {
    private List<T> _values;
    private Dict<string, int> _index;

    public void _init_() {
        self._values = [];
        self._index = {};
    }

    private string _key(T value) {
        return typeof(value) + ":" + string(value);
    }

    public void add(T value) {
        string key = self._key(value);
        if (!self._index.contains(key)) {
            self._index.add(key, self._values.size());
            self._values.add(value);
        }
    }

    public void addAll(List<T> values) {
        foreach (T value; value in values) {
            self.add(value);
        }
    }

    public void remove(T value) {
        string key = self._key(value);
        if (!self._index.contains(key)) return;

        int index = self._index[key];
        self._values.remove(index);
        self._index.remove(key);

        int i = index;
        while (i < self._values.size()) {
            self._index.add(self._key(self._values[i]), i);
            i = i + 1;
        }
    }

    public bool contains(T value) {
        return self._index.contains(self._key(value));
    }

    public bool has(T value) {
        return self.contains(value);
    }

    public int size() {
        return self._values.size();
    }

    public bool empty() {
        return self._values.size() == 0;
    }

    public bool isEmpty() {
        return self._values.size() == 0;
    }

    public void clear() {
        self._values.clear();
        self._index.clear();
    }

    public List<T> toList() {
        return self._values;
    }

    public List<T> values() {
        return self._values;
    }

    public Set<T> unionWith(Set<T> otherSet) {
        Set<T> result;
        result.addAll(self._values);
        result.addAll(otherSet.toList());
        return result;
    }

    public Set<T> intersection(Set<T> otherSet) {
        Set<T> result;
        foreach (T value; value in self._values) {
            if (otherSet.contains(value)) {
                result.add(value);
            }
        }
        return result;
    }

    public Set<T> difference(Set<T> otherSet) {
        Set<T> result;
        foreach (T value; value in self._values) {
            if (!otherSet.contains(value)) {
                result.add(value);
            }
        }
        return result;
    }

    /-
    Adds every element of another set to this set (in place).
    把另一个集合的全部元素加入当前集合（就地修改）。
    -/
    public void addAllFrom(Set<T> otherSet) {
        foreach (T value; value in otherSet._values) {
            self.add(value);
        }
    }

    /-
    Returns a new set containing elements present in either set.
    返回包含两个集合所有元素的并集（新集合）。
    -/
    public Set<T> clone() {
        Set<T> result;
        result.addAll(self._values);
        return result;
    }

    /-
    Returns a new set of elements present in exactly one of the two sets.
    返回只出现在两个集合之一的元素组成的新集合（对称差集）。
    -/
    public Set<T> symmetricDifference(Set<T> otherSet) {
        Set<T> result;
        foreach (T value; value in self._values) {
            if (!otherSet.contains(value)) { result.add(value); }
        }
        foreach (T value; value in otherSet._values) {
            if (!self.contains(value)) { result.add(value); }
        }
        return result;
    }

    /-
    True when every element of this set is also in otherSet.
    当且仅当当前集合的所有元素都在 otherSet 中时返回 true。
    -/
    public bool isSubsetOf(Set<T> otherSet) {
        foreach (T value; value in self._values) {
            if (!otherSet.contains(value)) { return false; }
        }
        return true;
    }

    /-
    True when this set contains every element of otherSet.
    当且仅当当前集合包含 otherSet 的全部元素时返回 true。
    -/
    public bool isSupersetOf(Set<T> otherSet) {
        return otherSet.isSubsetOf(self);
    }

    /-
    True when the two sets have no elements in common.
    两个集合没有共同元素时返回 true。
    -/
    public bool disjoint(Set<T> otherSet) {
        foreach (T value; value in self._values) {
            if (otherSet.contains(value)) { return false; }
        }
        return true;
    }

    /-
    True when both sets contain exactly the same elements.
    两个集合包含完全相同的元素时返回 true。
    -/
    public bool equals(Set<T> otherSet) {
        if (self.size() != otherSet.size()) { return false; }
        return self.isSubsetOf(otherSet);
    }

    /-
    Removes every element of otherSet from this set (in place).
    从当前集合中删除 otherSet 的所有元素（就地修改）。
    -/
    public void removeAll(Set<T> otherSet) {
        foreach (T value; value in otherSet._values) {
            self.remove(value);
        }
    }

    /-
    Keeps only elements that also occur in otherSet (in place).
    只保留同时出现在 otherSet 中的元素（就地修改）。
    -/
    public void retainAll(Set<T> otherSet) {
        int i = 0;
        while (i < self._values.size()) {
            if (!otherSet.contains(self._values[i])) {
                self.remove(self._values[i]);
            } else {
                i = i + 1;
            }
        }
    }

    public string toString() {
        return "Set(" + self._values.join(", ") + ")";
    }
}
