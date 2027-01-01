/-
## Heap (module)
A simple but useful heap implementation.

一个简单但实用的堆实现

### 示例
```vox
using Code;
using Code.heap.*;

class Less {
    public bool _call_(int a, int b) {
        return a < b;
    }
}

void demo() {
    Heap<int, Less> heap = Heap<int, Less>(new Less());

    heap.push(5);
    heap.push(1);
    heap.push(3);

    int? top;
    heap.peek(ref top);
    if (top != null) {
        Debug.log(top); // 1
    }

    int? value = heap.pop();
    if (value != null) {
        Debug.log(value); // 1
    }

    Debug.log(heap.size()); // 2
}
```
-/

using Code;

template <typename T, typename Compare>
class Heap {
    private List<T> _inner;
    private Compare _compare;

    self _init_(Compare compare) {
        self._inner = [];
        self._compare = compare;
    }

    Heap<T, Compare> from_list(Compare compare, List<T> l) {
        Heap<T, Compare> heap = Heap<T, Compare>(compare);
        heap._inner = l;
        heap.rebuild();
        return heap;
    }

    void push(T value) {
        self._inner.add(value);
        self.sift_up(self._inner.size() - 1);
    }

    T? pop() {
        if (self._inner.empty()) {
            return null;
        }

        // 诶哟我 List<T> 没有 swap() 啊
        // self._inner.swap(0, -1);
        T temp = self._inner[0];
        self._inner[0] = self._inner[-1];
        self._inner[-1] = temp;
        // 为啥也没有 pop() 啊
        // T? result = self._inner.pop();
        T result = self._inner[-1];
        self._inner.remove(-1);
        if (!self._inner.empty()) {
            self.sift_down(0);
        }
        return result;
    }

    void peek(ref T? out) {
        if (self._inner.empty()) {
            out = null;
            return;
        }

        out = self._inner[0];
    }

    int size() {
        return self._inner.size();
    }

    void clear() {
        self._inner.clear();
    }

    void rebuild() {
        for (int i = self._inner.size() / 2 - 1; i >= 0; i--) {
            self.sift_down(i);
        }
    }

    private void sift_up(int i) {
        while (true) {
            if (i == 0) {
                break;
            }

            int parent = (i - 1) / 2;
            if (!self._compare(self._inner[i], self._inner[parent])) {
                break;
            }

            // 没有 swap() 好麻烦
            // self._inner.swap(i, parent);
            T temp = self._inner[i];
            self._inner[i] = self._inner[parent];
            self._inner[parent] = temp;
            i = parent;
        }
    }

    private void sift_down(int i) {
        int n = self._inner.size();

        while (true) {
            int left = 2 * i + 1;
            if (left >= n) {
                break;
            }

            int right = left + 1;
            int best;
            if (right < n && self._compare(self._inner[right], self._inner[left])) {
                best = right;
            } else {
                best = left;
            }

            if (!self._compare(self._inner[best], self._inner[i])) {
                break;
            }

            // 我说 List<T> 就该有 swap()
            // self._inner.swap(i, best);
            T temp = self._inner[i];
            self._inner[i] = self._inner[best];
            self._inner[best] = temp;
            i = best;
        }
    }
}
