/*
 * Copyright (c) 2025 Diogo Ivo <diogo.ivo@tecnico.ulisboa.pt>
 * SPDX-License-Identifier: MIT
 */

#ifndef TEGRA_TASK_H
#define TEGRA_TASK_H

#include "util/u_dynarray.h"

#include "tegra_bo.h"
#include "tegra_engine.h"

static inline uint32_t host1x_opcode_incr(unsigned offset, unsigned count)
{
   return (1 << 28) | (offset << 16) | count;
}

static inline uint32_t host1x_opcode_nonincr(unsigned offset, unsigned count)
{
   return (2 << 28) | (offset << 16) | count;
}

struct tegra_task {
   struct util_dynarray cmds;
   struct util_dynarray relocs;

   struct tegra_engine *engine;
};

struct tegra_task *tegra_task_create(struct tegra_engine *engine);
void tegra_task_delete(struct tegra_task *task);
void tegra_task_clear(struct tegra_task *task);

void tegra_task_add_cmd(struct tegra_task *task, uint32_t method,
                        uint32_t value);
bool tegra_task_add_reloc(struct tegra_task *task, uint32_t method,
                          struct tegra_bo *bo);
void tegra_task_add_syncpoint(struct tegra_task *task,
                              struct pipe_fence_handle *fence);

bool tegra_task_submit(struct tegra_task *task,
                       struct pipe_fence_handle *fence);

#endif /* TEGRA_TASK_H */
