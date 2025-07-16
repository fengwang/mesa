/*
 * Copyright (c) 2025 Diogo Ivo <diogo.ivo@tecnico.ulisboa.pt>
 * SPDX-License-Identifier: MIT
 */

#ifndef TEGRA_FENCE_H
#define TEGRA_FENCE_H

#include <stdint.h>

#include "pipe/p_video_codec.h"

#include "tegra_engine.h"

struct pipe_fence_handle {
   struct tegra_engine *engine;
   uint32_t syncpt_value;
};

struct pipe_fence_handle *tegra_fence_create(struct tegra_engine *engine);
void tegra_fence_destroy(struct pipe_video_codec *pcodec,
                         struct pipe_fence_handle *fence);

uint32_t tegra_fence_get_id(struct pipe_fence_handle *fence);
void tegra_fence_set_value(struct pipe_fence_handle *fence,
                           uint32_t value);

int tegra_fence_wait(struct pipe_video_codec *codec,
                     struct pipe_fence_handle *fence,
                     uint64_t timeout_ns);

#endif /* TEGRA_FENCE_H */
