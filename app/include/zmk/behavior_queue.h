/*
 * Copyright (c) 2022 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <zephyr/kernel.h>
#include <stdint.h>
#include <zmk/behavior.h>

int zmk_behavior_queue_add(const struct zmk_behavior_binding_event *event,
                           const struct zmk_behavior_binding behavior, bool press, uint32_t wait);

// Queue both halves of a tap as one item. Wait in ms before releasing.
int zmk_behavior_queue_tap(const struct zmk_behavior_binding_event *event,
                           const struct zmk_behavior_binding binding, uint32_t wait);
