# threadPool — 固定线程池 设计文档

## 1. 设计目标

MQTT 消息处理线程池。每收到一条消息，从线程池分配一个工作线程处理。

| 特性 | 说明 |
|------|------|
| 线程模型 | 固定数量工作线程，启动时创建 |
| 任务队列 | 复用 linkedList (`push_back` 投递, `list_for_each` + `list_remove` 取走) |
| 同步 | `pthread_mutex_t` + `pthread_cond_t` |
| 满队列策略 | 无限制（链表动态扩容），不阻塞 |
| 依赖 | `linkedList`, `pthread` (POSIX) |
| 标准 | C11 |

---

## 2. 架构

```
MQTT 消息到达 (epoll 回调)
     │
     ▼
thread_pool_submit(pool, handle_msg, msg)
     │
     ▼  lock → list_push_back → signal → unlock
     │
     ▼
工作线程 1 ── wait ──► lock → take task → unlock → 执行回调 → loop
工作线程 2 ── wait ──► lock → take task → unlock → 执行回调 → loop
工作线程 3 ── wait ──► lock → take task → unlock → 执行回调 → loop
```

---

## 3. 数据结构

```c
/**
 * @brief 线程池
 */
typedef struct _THREAD_POOL_
{
    LIST_HEAD       *task_queue;   /**< 任务队列 (linkedList) */
    pthread_t       *workers;      /**< 工作线程数组 */
    int32_t          num_threads;  /**< 线程数 */
    pthread_mutex_t  mutex;        /**< 保护任务队列 */
    pthread_cond_t   cond;         /**< 唤醒空闲工作线程 */
    int32_t          running;      /**< 运行标志 */
    int32_t          active_count; /**< 正在执行的任务数 */
} THREAD_POOL;
```

4 字节对齐：`task_queue`(8) + `workers`(8) + `num_threads`(4) + `mutex`(~40) + `cond`(~48) + `running`(4) + `active_count`(4)，末尾两个 4 字节成员对齐后整体为 8 的倍数，4 字节对齐自然满足。

---

## 4. API

```c
/*===========================================================================
 * 生命周期
 *===========================================================================*/

/**
 * @brief 创建线程池
 *
 * 创建 num_threads 个工作线程，初始化任务队列。
 *
 * @param[in] num_threads 工作线程数量（>0）
 * @return 成功返回线程池指针，失败返回 NULL
 */
THREAD_POOL *thread_pool_create(int32_t num_threads);

/**
 * @brief 销毁线程池
 *
 * 等待所有任务完成，通知工作线程退出，释放所有资源。
 *
 * @param[in] pool 线程池指针，传 NULL 无操作
 */
void thread_pool_destroy(THREAD_POOL *pool);

/*===========================================================================
 * 任务提交
 *===========================================================================*/

/**
 * @brief 提交任务
 *
 * 将任务加入队列，唤醒一个空闲工作线程。
 * 可在任意线程中调用（MQTT 回调中调用）。
 *
 * @param[in] pool 线程池指针
 * @param[in] cb   任务回调函数
 * @param[in] arg  用户上下文指针
 * @return 成功返回 0，失败返回 -1
 */
int32_t thread_pool_submit(THREAD_POOL *pool, void (*cb)(void *), void *arg);

/**
 * @brief 等待所有已提交任务完成
 *
 * 阻塞直到 active_count 归零。
 *
 * @param[in] pool 线程池指针
 */
void thread_pool_wait(THREAD_POOL *pool);
```

---

## 5. 工作线程逻辑

```c
static void *worker_loop(void *arg)
{
    THREAD_POOL *pool = (THREAD_POOL *) arg;
    void        *task = NULL;

    while (1)
    {
        pthread_mutex_lock(&pool->mutex);

        /* 等待任务 */
        while ((0 != pool->running) && (NULL == pool->task_queue->first))
        {
            pthread_cond_wait(&pool->cond, &pool->mutex);
        }

        /* 退出检查 */
        if ((0 == pool->running) && (NULL == pool->task_queue->first))
        {
            pthread_mutex_unlock(&pool->mutex);
            break;
        }

        /* 取出队首任务 */
        list_for_each(task, pool->task_queue)
        {
            list_remove(pool->task_queue, _n);
            break;
        }

        pool->active_count++;
        pthread_mutex_unlock(&pool->mutex);

        /* 执行任务（不持锁） */
        ((void (*)(void *)) task)(???);
        // task 是 data 指针，需要包装成 {cb, arg} 结构

        pthread_mutex_lock(&pool->mutex);
        pool->active_count--;
        pthread_mutex_unlock(&pool->mutex);
    }

    return NULL;
}
```

---

## 6. 任务包装

`list_push_back` 只能存一个 `void *`，任务需要同时存 `cb` 和 `arg`，需内部包装：

```c
/**
 * @brief 任务包装
 */
typedef struct _TASK_
{
    void (*cb)(void *);  /**< 回调函数 */
    void *arg;           /**< 用户上下文 */
} TASK;
```

提交时动态分配 `TASK`，工作线程执行后释放。

---

## 7. 与 timer_sched 集成

```c
/* MQTT 收到消息时 —— 在 epoll fd_cb_t 回调中 */
static void on_mqtt_message(int fd, uint32_t events, void *arg)
{
    MQTT_CTX  *mqtt = (MQTT_CTX *) arg;
    MSG       *msg = mqtt_read_message(mqtt);

    if (NULL != msg)
    {
        /* 不阻塞 epoll 循环，提交到线程池处理 */
        thread_pool_submit(pool, process_message, msg);
    }
}
```

---

## 8. 设计取舍

| 决策 | 选择 | 权衡 |
|------|------|------|
| 任务队列 | linkedList | 复用现有库，动态扩缩，O(1) 操作 |
| 同步 | mutex + cond | POSIX 标准，泰山派原生支持 |
| 任务分配 | TASK 包装 | 每次 submit 一次 malloc，可优化为内存池 |
| 线程数 | 固定 | 避免消息风暴撑爆系统 |
| 满队列 | 无限制 | 极端情况内存耗尽，后续可加限流 |

---

## 9. 文件规划

```
threadPool/
├── CMakeLists.txt
├── include/
│   └── thread_pool.h
├── src/
│   └── thread_pool.c
├── tests/
│   ├── unity.h
│   └── test_thread_pool.c
├── examples/
│   └── pool_demo.c
└── docs/
    └── design.md
```

依赖关系：`threadPool` → `linkedList`（通过 CMake `add_subdirectory`）。
