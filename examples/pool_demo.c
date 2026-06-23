/**
 * @file    pool_demo.c
 * @brief   线程池使用演示
 *
 * @details 模拟 MQTT 消息处理：主线程提交任务，工作线程处理。
 *
 * @author  threadPool
 * @version 1.0.0
 * @date    2024
 *
 * @copyright MIT License
 */

#include "thread_pool.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

/**
 * @brief 模拟 MQTT 消息
 */
typedef struct _MSG_
{
    int32_t     id;
    const char *topic;
    const char *payload;
} MSG;

/**
 * @brief 处理消息（在工作线程中执行）
 *
 * @param[in] arg 指向 MSG 的指针
 */
static void handle_message(void *arg)
{
    MSG *msg = (MSG *) arg;

    struct timespec ts = {0, 50000000};

    nanosleep(&ts, NULL);
    printf("  [worker] msg #%d: %s -> %s\n", msg->id, msg->topic, msg->payload);
}

/**
 * @brief 程序入口
 *
 * @return EXIT_SUCCESS
 */
int32_t main(void)
{
    MSG messages[] = {
        {1, "sensor/temp", "25.0"},     {2, "sensor/humid", "60"},
        {3, "device/status", "online"}, {4, "sensor/temp", "25.3"},
        {5, "sensor/humid", "61"},
    };
    int32_t      num_msgs = 5;
    int32_t      i = 0;
    THREAD_POOL *pool = NULL;

    printf("=== 线程池 MQTT 消息处理演示 ===\n\n");

    pool = thread_pool_create(2);
    if (NULL == pool)
    {
        return EXIT_FAILURE;
    }

    printf("提交 %d 条消息到线程池（2个工作线程）...\n\n", num_msgs);

    for (i = 0; i < num_msgs; i++)
    {
        thread_pool_submit(pool, handle_message, &messages[i]);
    }

    printf("等待处理完成...\n");
    thread_pool_wait(pool);

    printf("\n全部处理完成。\n");

    thread_pool_destroy(pool);

    return EXIT_SUCCESS;
}
