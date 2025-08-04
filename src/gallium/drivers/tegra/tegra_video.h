/*
 * Copyright (c) 2025 Diogo Ivo <diogo.ivo@tecnico.ulisboa.pt>
 * SPDX-License-Identifier: MIT
 */

#ifndef TEGRA_VIDEO_H
#define TEGRA_VIDEO_H

#include "pipe/p_video_codec.h"

#include "tegra_context.h"
#include "tegra_resource.h"
#include "tegra_screen.h"
#include "tegra_task.h"

struct tegra_video_codec {
   struct pipe_video_codec base;
   struct tegra_task *task;
};

static inline struct tegra_video_codec *
to_tegra_codec(struct pipe_video_codec *pcodec)
{
   return (struct tegra_video_codec *)pcodec;
}

struct pipe_video_codec *
tegra_video_create_video_codec(struct pipe_context *context,
                               const struct pipe_video_codec *templat);
void tegra_video_destroy_video_codec(struct tegra_video_codec *codec);

void tegra_video_set_decoded_data(struct tegra_resource *decoded_data[3],
                                  struct pipe_video_buffer *buffer);

void tegra_video_init(struct tegra_screen *screen);
void tegra_video_fini(struct tegra_screen *screen);
void tegra_video_init_context(struct tegra_context *context);

#endif /* TEGRA_VIDEO_H */
