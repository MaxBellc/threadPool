/**
 * @file    thread_pool.c
 * @brief   固定线程池实现
 *
 * @details 基于 linkedList (任务队列) + pthread (同步)。
 *          - 主线程 list_push_back 投递任务
 *          - 工作线程 list_remove(pool->task_queue->first) 取任务
 *          - mutex + condition variable 实现空闲休眠/有任务唤醒
 *
 * @author  threadPool
 * @version 1.0.0
 * @date    2024
 *
 * @copyright MIT License
 */

#define _POSIX_C_SOURCE 199309L

#include "thread_pool.h"
#include "list.h"

#include <pthread.h>
#include <stdlib.h>
#include <time.h>

/*===========================================================================
 * 内部数据结构
 *===========================================================================*/

/**
 * @brief 任务包装
 *
 * 链表只存一个 void *，任务需要同时携带回调函数和用户参数。
 */
typedef struct _TASK_
{
    void (*cb)(void *); /**< 回调函数 */
    void *arg;          /**< 用户上下文 */
} TASK;

/**
 * @brief 线程池（完整定义）
 */
typedef struct _THREAD_POOL_
{
    LIST_HEAD      *task_queue;   /**< 任务队列 */
    pthread_t      *workers;      /**< 工作线程数组 */
    pthread_mutex_t mutex;        /**< 保护任务队列 */
    pthread_cond_t  cond;         /**< 唤醒空闲工作线程 */
    int32_t         num_threads;  /**< 线程数 */
    int32_t         running;      /**< 运行标志 */
    int32_t         active_count; /**< 正在执行的任务数 */
} THREAD_POOL;

/*===========================================================================
 * 内部辅助函数
 *===========================================================================*/

/**
 * @brief 从队列取出一个任务
 *
 * 调用者必须持有 mutex。
 *
 * @param[in] pool 线程池指针
 * @return 任务指针，队列空返回 NULL
 */
static TASK *dequeue_task(THREAD_POOL *pool)
{
    LIST_NODE *first_node = NULL;
    TASK      *task = NULL;

    first_node = pool->task_queue->first;

    if (NULL == first_node)
    {
        return NULL;
    }

    task = (TASK *) list_remove(pool->task_queue, first_node);

    return task;
}

/**
 * @brief 工作线程主循环
 *
 * @param[in] arg 线程池指针
 * @return NULL
 */
static void *worker_loop(void *arg)
{
    THREAD_POOL *pool = (THREAD_POOL *) arg;
    TASK        *task = NULL;

    while (1)
    {
        pthread_mutex_lock(&pool->mutex);

        /* 等待任务 */
        while ((0 != pool->running) && (NULL == pool->task_queue->first))
        {
            pthread_cond_wait(&pool->cond, &pool->mutex);
        }

        /* 退出条件: running=0 且 队列空 */
        if ((0 == pool->running) && (NULL == pool->task_queue->first))
        {
            pthread_mutex_unlock(&pool->mutex);
            break;
        }

        task = dequeue_task(pool);
        pool->active_count++;
        pthread_mutex_unlock(&pool->mutex);

        /* 执行任务（不持锁） */
        if (NULL != task)
        {
            task->cb(task->arg);
            free(task);
        }

        pthread_mutex_lock(&pool->mutex);
        pool->active_count--;
        pthread_mutex_unlock(&pool->mutex);
    }

    return NULL;
}

/*===========================================================================
 * 公共 API 实现
 *===========================================================================*/

/**
 * @brief 创建线程池
 *
 * @param[in] num_threads 工作线程数量（>0）
 * @return 成功返回线程池指针，失败返回 NULL
 */
THREAD_POOL *thread_pool_create(int32_t num_threads)
{
    int32_t      i = 0;
    THREAD_POOL *pool = NULL;

    if (0 >= num_threads)
    {
        return NULL;
    }

    pool = calloc(1, sizeof(THREAD_POOL));

    if (NULL == pool)
    {
        return NULL;
    }

    pool->task_queue = list_create();

    if (NULL == pool->task_queue)
    {
        goto fail_queue;
    }

    pool->workers = calloc((size_t) num_threads, sizeof(pthread_t));

    if (NULL == pool->workers)
    {
        goto fail_workers;
    }

    pthread_mutex_init(&pool->mutex, NULL);
    pthread_cond_init(&pool->cond, NULL);
    pool->num_threads = num_threads;
    pool->running = 1;
    pool->active_count = 0;

    for (i = 0; i < num_threads; i++)
    {
        if (0 != pthread_create(&pool->workers[i], NULL, worker_loop, pool))
        {
            /* 创建失败：通知已创建的线程退出 */
            pthread_mutex_lock(&pool->mutex);
            pool->running = 0;
            pthread_cond_broadcast(&pool->cond);
            pthread_mutex_unlock(&pool->mutex);

            /* 等待已创建的线程退出 */
            pool->num_threads = i;
            thread_pool_destroy(pool);
            return NULL;
        }
    }

    return pool;

fail_workers:
    list_destroy(pool->task_queue);

fail_queue:
    free(pool);
    return NULL;
}

/**
 * @brief 销毁线程池
 *
 * @param[in] pool 线程池指针，传 NULL 无操作
 */
void thread_pool_destroy(THREAD_POOL *pool)
{
    int32_t i = 0;

    if (NULL == pool)
    {
        return;
    }

    /* 通知所有线程退出 */
    pthread_mutex_lock(&pool->mutex);
    pool->running = 0;
    pthread_cond_broadcast(&pool->cond);
    pthread_mutex_unlock(&pool->mutex);

    /* 等待所有线程退出 */
    for (i = 0; i < pool->num_threads; i++)
    {
        pthread_join(pool->workers[i], NULL);
    }

    /* 释放资源 */
    pthread_cond_destroy(&pool->cond);
    pthread_mutex_destroy(&pool->mutex);
    free(pool->workers);
    list_destroy(pool->task_queue);
    free(pool);

    return;
}

/**
 * @brief 提交任务
 *
 * @param[in] pool 线程池指针
 * @param[in] cb   任务回调函数
 * @param[in] arg  用户上下文指针
 * @return 成功返回 0，失败返回 -1
 */
int32_t thread_pool_submit(THREAD_POOL *pool, void (*cb)(void *), void *arg)
{
    TASK *task = NULL;

    if ((NULL == pool) || (NULL == cb))
    {
        return -1;
    }

    task = calloc(1, sizeof(TASK));

    if (NULL == task)
    {
        return -1;
    }

    task->cb = cb;
    task->arg = arg;

    pthread_mutex_lock(&pool->mutex);

    if (NULL == list_push_back(pool->task_queue, task))
    {
        pthread_mutex_unlock(&pool->mutex);
        free(task);
        return -1;
    }

    pthread_cond_signal(&pool->cond);
    pthread_mutex_unlock(&pool->mutex);

    return 0;
}

/**
 * @brief 等待所有已提交任务完成
 *
 * @param[in] pool 线程池指针
 */
void thread_pool_wait(THREAD_POOL *pool)
{
    struct timespec ts = {0, 1000000};

    if (NULL == pool)
    {
        return;
    }

    while (1)
    {
        pthread_mutex_lock(&pool->mutex);

        if ((NULL == pool->task_queue->first) && (0 == pool->active_count))
        {
            pthread_mutex_unlock(&pool->mutex);
            break;
        }
        pthread_mutex_unlock(&pool->mutex);

        nanosleep(&ts, NULL);
    }

    return;
}
