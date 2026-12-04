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

    public string toString() {
        return "Set(" + self._values.join(", ") + ")";
    }
}
