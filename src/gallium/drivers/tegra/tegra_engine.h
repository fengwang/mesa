/*
 * Copyright (c) 2025 Diogo Ivo <diogo.ivo@tecnico.ulisboa.pt>
 * SPDX-License-Identifier: MIT
 */

#ifndef TEGRA_ENGINE_H
#define TEGRA_ENGINE_H

#include "pipe/p_video_codec.h"
#include "pipe/p_video_enums.h"

#include "util/u_hash_table.h"

#include "tegra_bo.h"
#include "tegra_screen.h"

enum host1x_classes {
   HOST1X_CLASS_NVJPG = 0xC0
};

struct tegra_engine_ops {
   struct pipe_video_codec *
       (*create_video_codec)(struct pipe_context *context,
                             const struct pipe_video_codec *templat);
   int (*get_video_param)(enum pipe_video_profile profile,
                          enum pipe_video_entrypoint entrypoint,
                          enum pipe_video_cap param);
   bool (*is_video_format_supported)(enum pipe_format format,
                                     enum pipe_video_profile profile,
                                     enum pipe_video_entrypoint entrypoint);
};

struct tegra_engine {
   uint32_t class;
   uint32_t context;
   uint32_t flags;
   uint32_t version;
   uint32_t capabilities;

   uint32_t syncpoint_id;

   const struct tegra_engine_ops *ops;

   struct hash_table *mapped_bos;

   struct tegra_bo *status;

   struct tegra_screen *screen;
};

struct tegra_engine *tegra_engine_init(struct tegra_screen *screen,
                                       uint32_t class, uint32_t flags);
void tegra_engine_close(struct tegra_engine *engine);

uint32_t tegra_engine_map_bo(struct tegra_engine *engine, struct tegra_bo *bo,
                             uint32_t flags);
bool tegra_engine_unmap_bo(struct tegra_engine *engine, struct tegra_bo *bo);

extern const struct tegra_engine_ops cle7d0_ops;

#endif /* TEGRA_ENGINE_H */
