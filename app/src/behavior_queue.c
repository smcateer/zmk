/*
 * Copyright (c) 2022 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 */

#include <zmk/behavior_queue.h>
#include <zmk/behavior.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <drivers/behavior.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

struct q_item {
    uint32_t position;
#if IS_ENABLED(CONFIG_ZMK_SPLIT)
    uint8_t source;
#endif
    struct zmk_behavior_binding binding;
    bool press : 1;
    bool tap : 1;
    uint32_t wait : 30;
};

K_MSGQ_DEFINE(zmk_behavior_queue_msgq, sizeof(struct q_item), CONFIG_ZMK_BEHAVIORS_QUEUE_SIZE, 4);

static void behavior_queue_process_next(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(queue_work, behavior_queue_process_next);

static void behavior_queue_process_next(struct k_work *work) {
    // Reserve the release outside the FIFO before invoking a paired tap.
    // No second enqueue can fail or leave a delayed press without an up.
    static struct q_item release;
    static bool releasing;
    struct q_item item = {.wait = 0};

    while (releasing || k_msgq_get(&zmk_behavior_queue_msgq, &item, K_NO_WAIT) == 0) {
        if (releasing) {
            item = release;
            releasing = false;
        } else if (item.tap) {
            release = item;
            release.press = false;
            release.wait = 0;
            releasing = true;
        }
        LOG_DBG("Invoking %s: 0x%02x 0x%02x", item.binding.behavior_dev, item.binding.param1,
                item.binding.param2);

        struct zmk_behavior_binding_event event = {.position = item.position,
                                                   .timestamp = k_uptime_get(),
#if IS_ENABLED(CONFIG_ZMK_SPLIT)
                                                   .source = item.source
#endif
        };

        if (item.press) {
            zmk_behavior_invoke_binding(&item.binding, event, true);
        } else {
            zmk_behavior_invoke_binding(&item.binding, event, false);
        }

        LOG_DBG("Processing next queued behavior in %dms", item.wait);

        if (item.wait > 0) {
            k_work_schedule(&queue_work, K_MSEC(item.wait));
            break;
        }
    }
}

static int enqueue(const struct zmk_behavior_binding_event *event,
                   const struct zmk_behavior_binding binding, bool press, uint32_t wait, bool tap) {
    struct q_item item = {
        .press = press,
        .tap = tap,
        .binding = binding,
        .wait = wait,
        .position = event->position,
#if IS_ENABLED(CONFIG_ZMK_SPLIT)
        .source = event->source,
#endif
    };

    const int ret = k_msgq_put(&zmk_behavior_queue_msgq, &item, K_NO_WAIT);
    if (ret < 0) {
        return ret;
    }

    if (!k_work_delayable_is_pending(&queue_work)) {
        behavior_queue_process_next(&queue_work.work);
    }

    return 0;
}

int zmk_behavior_queue_add(const struct zmk_behavior_binding_event *event,
                           const struct zmk_behavior_binding binding, bool press, uint32_t wait) {
    return enqueue(event, binding, press, wait, false);
}

int zmk_behavior_queue_tap(const struct zmk_behavior_binding_event *event,
                           const struct zmk_behavior_binding binding, uint32_t wait) {
    return enqueue(event, binding, true, wait, true);
}
