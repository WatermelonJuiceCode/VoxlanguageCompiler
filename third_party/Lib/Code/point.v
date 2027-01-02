/-
## point (module)
Low-level non-owning pointers for Vox: `Point<T>`.

`Point<T>` is a class exported by this `point` module. Import it with
`from Code/point using Point` (or use `point.Point<T>` after importing the
module); it is not a global built-in type. Once imported, it maps to the inline
C++ `vox::VoxPoint<T>` wrapper. It stores one raw pointer, has no heap
allocation and no reference counting. Obtain one with `ref value` /
`ref obj.field` / `ref list[i]`; the pointed-to object must outlive the Point.

Vox 底层非拥有指针 `Point<T>`：它是 `point` 模块导出的类，必须通过
`from Code/point using Point` 导入（或导入模块后写 `point.Point<T>`），
不是全局内建类型。导入后它直接映射为内联的 C++ `vox::VoxPoint<T>`，
没有堆分配、没有引用计数。目标对象的生命周期必须长于指针。
-/
using Code;

// This declaration is the Vox-visible type shell. The actual operation set is
// mapped to the inline vox::VoxPoint<T> template in the runtime header.
// The method signatures below are declared so IDE completion / type inspection
// can see the Point members; calls are implemented by the inline runtime wrapper.
//
// 这些成员签名供 IDE 自动补全与类型检查使用；实际调用由内联运行时模板实现。
template <typename T>
class Point {
    /-
    Dereferences the pointer and returns the value stored at the target.
    解引用指针，读取目标值。
    -/
    public T get() const {
        return self.get();
    }

    /-
    Writes value to the pointed-to storage.
    将 value 写回指针指向的存储。
    -/
    public void set(T value) const {
        self.set(value);
    }

    /-
    Returns the raw address as an int64 value.
    返回 int64 形式的原始地址。
    -/
    public int64 getAddress() const {
        return self.getAddress();
    }

    /-
    Returns true when this is a null pointer.
    空指针时返回 true。
    -/
    public bool isNull() const {
        return self.isNull();
    }
}

