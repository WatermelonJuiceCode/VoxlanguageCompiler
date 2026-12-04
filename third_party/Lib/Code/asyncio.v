/-
## asyncio (module)
Start work in the background and collect the result later: hand a function to
`run()` and it gives you a Task you can poll or wait on.

在后台启动任务，稍后再取结果：把函数交给 `run()`，
就能拿到一个可以查询或等待的 Task。
-/
using Code;

// ★ 户口：给 Vox 类型检查用，C++ 生成时会被 mapTypeToC 替换成 vox::Task
/-
A handle to a value that will arrive later. You rarely build one yourself,
`run()` hands it to you 😊

一个稍后才会到手的值的句柄。一般不用自己构造，`run()` 会给你。
-/
template <typename T>
class Task {
    // 什么都不写
}

extern {
    template <typename T>
    Task<T> vox_task_run(any fn);

    template <typename T>
    T vox_task_get(Task<T> h);

    template <typename T>
    bool vox_task_ready(Task<T> h);

    template <typename T>
    void vox_task_then(Task<T> h, void(T) cb);
}

/-
Kick off a background job and give back a Task you can wait on.
Args:
 - fn (any): the function or lambda to run in the background
Returns:
 - Task<T>: a handle whose value arrives later

启动一个后台任务，返回一个可以等待结果的 Task。
参数：
 - fn (any)：要在后台执行的函数或 lambda
返回：
 - Task<T>：之后能取到结果的句柄
-/
template <typename T>
Task<T> run(any fn) {
    return vox_task_run<T>(fn);
}