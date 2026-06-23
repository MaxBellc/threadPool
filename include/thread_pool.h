/**
 * @file    thread_pool.h
 * @brief   固定线程池
 *
 * @details 基于 linkedList + pthread 的固定线程池。
 *          主线程 submit 任务到队列，工作线程竞争取任务执行。
 *          适用于 MQTT 消息处理等生产者-消费者场景。
 *
 * @author  threadPool
 * @version 1.0.0
 * @date    2024
 *
 * @copyright MIT License
 */

#ifndef THREAD_POOL_H
#define THREAD_POOL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/*===========================================================================
 * 不透明指针
 *===========================================================================*/

/**
 * @brief 线程池句柄（不透明）
 */
typedef struct _THREAD_POOL_ THREAD_POOL;

/*===========================================================================
 * 生命周期
 *===========================================================================*/

/**
 * @brief 创建线程池
 *
 * 创建 num_threads 个工作线程并初始化任务队列。
 *
 * @param[in] num_threads 工作线程数量（>0）
 * @return 成功返回线程池指针，失败返回 NULL
 */
THREAD_POOL *thread_pool_create(int32_t num_threads);

/**
 * @brief 销毁线程池
 *
 * 等待所有任务完成后通知工作线程退出，释放所有资源。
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
 * 将任务加入队列并唤醒一个空闲工作线程。可在任意线程中调用。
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
 * 阻塞直到任务队列为空且所有工作线程空闲。
 *
 * @param[in] pool 线程池指针
 */
void thread_pool_wait(THREAD_POOL *pool);

#ifdef __cplusplus
}
#endif

#endif /* THREAD_POOL_H */
