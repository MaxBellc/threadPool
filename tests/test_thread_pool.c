/**
 * @file    test_thread_pool.c
 * @brief   线程池单元测试
 *
 * @details 覆盖:
 *          - 创建/销毁
 *          - 单个任务提交执行
 *          - 多个任务并发执行
 *          - wait 等待完成
 *          - NULL 参数防御
 *
 * @author  threadPool
 * @version 1.0.0
 * @date    2024
 *
 * @copyright MIT License
 */

#include "thread_pool.h"
#include "unity.h"
#include <stdlib.h>
#include <time.h>

/*===========================================================================
 * 测试上下文
 *===========================================================================*/

/**
 * @brief 测试用计数器
 */
typedef struct _COUNTER_
{
    int32_t count;
    int32_t target;
} COUNTER;

/*===========================================================================
 * 测试回调
 *===========================================================================*/

/**
 * @brief 递增计数器
 *
 * @param[in] arg 指向 COUNTER 的指针
 */
static void increment(void *arg)
{
    COUNTER *c = (COUNTER *) arg;

    c->count++;
}

/**
 * @brief 递增计数器（带短暂延迟，模拟实际工作）
 *
 * @param[in] arg 指向 COUNTER 的指针
 */
static void increment_with_delay(void *arg)
{
    COUNTER *c = (COUNTER *) arg;

    struct timespec ts = {0, 10000000};

    nanosleep(&ts, NULL);
    c->count++;
}

/*===========================================================================
 * 测试用例
 *===========================================================================*/

/**
 * @brief 测试: 创建和销毁
 */
static void test_create_destroy(void)
{
    THREAD_POOL *pool = thread_pool_create(2);

    TEST_ASSERT_NOT_NULL(pool);

    thread_pool_destroy(pool);
}

/**
 * @brief 测试: 非法线程数
 */
static void test_invalid_thread_count(void)
{
    THREAD_POOL *pool = NULL;

    pool = thread_pool_create(0);
    TEST_ASSERT_NULL(pool);

    pool = thread_pool_create(-1);
    TEST_ASSERT_NULL(pool);
}

/**
 * @brief 测试: 单个任务
 */
static void test_single_task(void)
{
    COUNTER      c = {0, 1};
    THREAD_POOL *pool = thread_pool_create(2);

    thread_pool_submit(pool, increment, &c);
    thread_pool_wait(pool);

    TEST_ASSERT_EQUAL(1, c.count);

    thread_pool_destroy(pool);
}

/**
 * @brief 测试: 多个任务并发
 */
static void test_multiple_tasks(void)
{
    COUNTER      c = {0, 100};
    int32_t      i = 0;
    THREAD_POOL *pool = thread_pool_create(4);

    for (i = 0; i < 100; i++)
    {
        thread_pool_submit(pool, increment, &c);
    }

    thread_pool_wait(pool);

    TEST_ASSERT_EQUAL(100, c.count);

    thread_pool_destroy(pool);
}

/**
 * @brief 测试: 带延迟的任务（真正并发）
 */
static void test_concurrent_with_delay(void)
{
    COUNTER      c = {0, 20};
    int32_t      i = 0;
    THREAD_POOL *pool = thread_pool_create(4);

    for (i = 0; i < 20; i++)
    {
        thread_pool_submit(pool, increment_with_delay, &c);
    }

    thread_pool_wait(pool);

    TEST_ASSERT_EQUAL(20, c.count);

    thread_pool_destroy(pool);
}

/**
 * @brief 测试: NULL 参数防御
 */
static void test_null_params(void)
{
    THREAD_POOL *pool = thread_pool_create(1);

    TEST_ASSERT_EQUAL(-1, thread_pool_submit(NULL, increment, NULL));
    TEST_ASSERT_EQUAL(-1, thread_pool_submit(pool, NULL, NULL));

    thread_pool_wait(NULL);

    thread_pool_destroy(NULL);
    thread_pool_destroy(pool);
}

/**
 * @brief 测试: 销毁自动等待完成
 */
static void test_destroy_waits_completion(void)
{
    COUNTER      c = {0, 50};
    int32_t      i = 0;
    THREAD_POOL *pool = thread_pool_create(2);

    for (i = 0; i < 50; i++)
    {
        thread_pool_submit(pool, increment, &c);
    }

    /* destroy 内部会等待所有任务完成 */
    thread_pool_destroy(pool);

    TEST_ASSERT_EQUAL(50, c.count);
}

/*===========================================================================
 * 测试入口
 *===========================================================================*/

TEST_MAIN(RUN_TEST(test_create_destroy); RUN_TEST(test_invalid_thread_count);
          RUN_TEST(test_single_task); RUN_TEST(test_multiple_tasks);
          RUN_TEST(test_concurrent_with_delay); RUN_TEST(test_null_params);
          RUN_TEST(test_destroy_waits_completion);)
