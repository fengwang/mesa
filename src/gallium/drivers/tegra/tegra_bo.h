/*
 * Copyright (c) 2025 Diogo Ivo <diogo.ivo@tecnico.ulisboa.pt>
 * SPDX-License-Identifier: MIT
 */

#ifndef TEGRA_BO_H
#define TEGRA_BO_H

#include "tegra_screen.h"

struct tegra_bo {
   struct tegra_screen *screen;

   uint64_t size;
   uint32_t flags;
   uint32_t handle;

   void *map;

   unsigned int refcount;
};

struct tegra_bo *tegra_bo_create(struct tegra_screen *screen,
                                 uint64_t size, uint32_t flags);

void tegra_bo_reference(struct tegra_bo *bo);
void tegra_bo_unreference(struct tegra_bo *bo);

void *tegra_bo_map(struct tegra_bo *bo);
void tegra_bo_unmap(struct tegra_bo *bo);

bool tegra_bo_export(struct tegra_bo *bo, struct winsys_handle *handle);

#endif /* TEGRA_BO_H */
