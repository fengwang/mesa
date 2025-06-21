/*
 * Copyright (c) 2025 Tomeu Vizoso <tomeu@tomeuvizoso.net>
 * SPDX-License-Identifier: MIT
 */

#ifndef H_ETNA_ML_PASSES
#define H_ETNA_ML_PASSES

#include "nir.h"

#include "etnaviv_ml.h"

bool
etna_ensure_nchw(nir_shader *psubgraph, struct etna_ml_subgraph *subgraph);

bool
etna_lower_strided_conv(nir_shader *psubgraph, struct etna_ml_subgraph *subgraph);

bool
etna_dead_transposes(nir_shader *psubgraph, struct etna_ml_subgraph *subgraph);

#endif
