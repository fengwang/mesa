/*
 * Copyright (c) 2023-2024 Tomeu Vizoso <tomeu@tomeuvizoso.net>
 * SPDX-License-Identifier: MIT
 */

#include <stdbool.h>
#include <unistd.h>
#include "pipe/p_state.h"
#include "util/macros.h"
#include "util/u_dynarray.h"
#include <sys/time.h>
#include "etnaviv_debug.h"
#include "etnaviv_ml.h"
#include "etnaviv_screen.h"
#include "glsl_types.h"
#include "nir.h"
#include "nir_builder.h"
#include "nir_builder_opcodes.h"
#include "nir_defines.h"
#include "nir_intrinsics.h"
#include "nir_intrinsics_indices.h"

#include "etnaviv_ml_passes.h"

static nir_def *
create_tensor(struct etna_ml_subgraph *subgraph, nir_builder *b, nir_def *tmpl, bool channels_last)
{
   unsigned tensor_idx = etna_ml_allocate_tensor(subgraph);
   struct glsl_tensor_description desc = *etna_ml_get_tensor_desc(tmpl);
   desc.channels_last = channels_last;

   const struct glsl_type *glsl_type = glsl_tensor_type(&desc);
   nir_variable *var = nir_variable_create(b->shader, nir_var_tensor, glsl_type, "intermediate");
   var->data.binding = tensor_idx;
   var->data.driver_location = tensor_idx;

   nir_deref_instr *ssa_val = nir_build_deref_var(b, var);

   return &ssa_val->def;
}

static void
add_transpose(struct etna_ml_subgraph *subgraph, nir_builder *b, nir_intrinsic_instr *intr, unsigned src_idx, bool last_to_first)
{
   b->cursor = nir_before_instr(&intr->instr);
   nir_def *interm_tensor = create_tensor(subgraph, b, intr->src[src_idx].ssa, false);
   if (last_to_first) {
      b->cursor = nir_before_instr(&intr->instr);
      nir_transpose(b, intr->src[src_idx].ssa, interm_tensor, .permutation = {0, 3, 1, 2});
   } else {
      b->cursor = nir_after_instr(&intr->instr);
      nir_transpose(b, interm_tensor, intr->src[src_idx].ssa, .permutation = {0, 2, 3, 1});
   }
   nir_src_rewrite(&intr->src[src_idx], interm_tensor);
}

bool
etna_ensure_nchw(nir_shader *psubgraph, struct etna_ml_subgraph *subgraph)
{
   bool progress = false;

   nir_foreach_function_impl(impl, psubgraph) {
      nir_builder b = nir_builder_create(impl);
      bool func_progress = false;

      nir_foreach_block(block, impl) {
         nir_foreach_instr(instr, block) {
            if (instr->type == nir_instr_type_intrinsic) {
               nir_intrinsic_instr *intr = nir_instr_as_intrinsic(instr);
               switch(intr->intrinsic) {
                  case nir_intrinsic_tensor_add: {
                     bool input_1_channels_last = etna_ml_get_tensor_desc(intr->src[0].ssa)->channels_last;
                     bool input_2_channels_last = etna_ml_get_tensor_desc(intr->src[1].ssa)->channels_last;
                     bool output_channels_last = etna_ml_get_tensor_desc(intr->src[2].ssa)->channels_last;

                     ML_DBG("conv2d: add transpose? %d\n", input_1_channels_last);
                     if (input_1_channels_last) {
                        /* The tensor is in channel-last, but the hardware needs channel-first */
                        add_transpose(subgraph, &b, intr, 0, true);
                        func_progress = true;
                     }

                     ML_DBG("conv2d: add transpose? %d\n", input_2_channels_last);
                     if (input_2_channels_last) {
                        /* The tensor is in channel-last, but the hardware needs channel-first */
                        add_transpose(subgraph, &b, intr, 1, true);
                        func_progress = true;
                     }

                     ML_DBG("conv2d: add detranspose? %d\n", output_channels_last);
                     if (output_channels_last) {
                        /* The output of the hardware is channel-first, but the graph is expecting channel-last */
                        add_transpose(subgraph, &b, intr, 2, false);

                        func_progress = true;
                     }
                     break;
                  }
                  case nir_intrinsic_conv2d: {
                     bool input_channels_last = etna_ml_get_tensor_desc(intr->src[0].ssa)->channels_last;
                     bool output_channels_last = etna_ml_get_tensor_desc(intr->src[3].ssa)->channels_last;

                     ML_DBG("conv2d: add transpose? %d\n", input_channels_last);
                     if (input_channels_last) {
                        /* The tensor is in channel-last, but the hardware needs channel-first */
                        add_transpose(subgraph, &b, intr, 0, true);
                        func_progress = true;
                     }

                     ML_DBG("conv2d: add detranspose? %d\n", output_channels_last);
                     if (output_channels_last) {
                        /* The output of the hardware is channel-first, but the graph is expecting channel-last */
                        add_transpose(subgraph, &b, intr, 3, false);

                        func_progress = true;
                     }
                     break;
                  }
                  default:
                     break;
               }
            }
         }
      }

      nir_progress(func_progress, impl, nir_metadata_none);

      progress |= func_progress;
   }

   return progress;
}

static bool
transposes_nullify(nir_intrinsic_instr *prev_intr, nir_intrinsic_instr *curr_intr)
{
   struct glsl_permutation prev = nir_intrinsic_permutation(prev_intr);
   struct glsl_permutation curr = nir_intrinsic_permutation(curr_intr);

   if (prev.dims[0] == 0 &&
       prev.dims[1] == 3 &&
       prev.dims[2] == 1 &&
       prev.dims[3] == 2 &&
       curr.dims[0] == 0 &&
       curr.dims[1] == 2 &&
       curr.dims[2] == 3 &&
       curr.dims[3] == 1) {
      /* Transpose + Detranspose */
      return true;
   } else if (prev.dims[0] == 0 &&
              prev.dims[1] == 2 &&
              prev.dims[2] == 3 &&
              prev.dims[3] == 1 &&
              curr.dims[0] == 0 &&
              curr.dims[1] == 3 &&
              curr.dims[2] == 1 &&
              curr.dims[3] == 2) {
      /* Detranspose + Transpose */
      return true;
   } else
      return false;
}

static void
get_graph_inputs(nir_function_impl *impl, struct util_dynarray *inputs)
{
   util_dynarray_init(inputs, NULL);
   util_dynarray_append(inputs, unsigned, 0);
}

static unsigned
tensor_idx_from_src(nir_instr *instr, unsigned src_idx)
{
   return nir_src_to_tensor_idx(&nir_instr_as_intrinsic(instr)->src[src_idx]);
}

#define for_each_consumer(impl, tensor_idx)                                 \
   nir_foreach_block(block, impl)                                           \
      nir_foreach_instr_safe(instr, block)                                  \
         if (instr->type == nir_instr_type_intrinsic &&                     \
               ((nir_instr_as_intrinsic(instr)->intrinsic == nir_intrinsic_conv2d &&     \
               tensor_idx_from_src(instr, 0) == tensor_idx) ||              \
               (nir_instr_as_intrinsic(instr)->intrinsic == nir_intrinsic_transpose &&  \
               tensor_idx_from_src(instr, 0) == tensor_idx) ||              \
               (nir_instr_as_intrinsic(instr)->intrinsic == nir_intrinsic_tensor_add && \
               false)))

#define for_each_transpose_safe(impl)                                 \
   nir_foreach_block(block, impl)                                           \
      nir_foreach_instr_safe(instr, block)                                  \
         if (instr->type == nir_instr_type_intrinsic &&                     \
             nir_instr_as_intrinsic(instr)->intrinsic == nir_intrinsic_transpose)

static bool
last_to_first(struct glsl_permutation perm)
{
   return perm.dims[0] == 0 &&
          perm.dims[1] == 3 &&
          perm.dims[2] == 1 &&
          perm.dims[3] == 2;
}

static bool
check_dead_transposes(nir_function_impl *impl, nir_instr *instr, bool first_to_last, struct util_dynarray *candidates)
{
   unsigned output_idx = 0;

   if (instr->type == nir_instr_type_intrinsic) {
      nir_intrinsic_instr *intr = nir_instr_as_intrinsic(instr);
      switch(intr->intrinsic) {
         case nir_intrinsic_transpose: {
            struct glsl_permutation perm = nir_intrinsic_permutation(intr);
            if (first_to_last && last_to_first(perm)) {
               util_dynarray_append(candidates, nir_instr *, instr);
               return true;
            } else
               return false;
            break;
         }
         case nir_intrinsic_tensor_add:
         case nir_intrinsic_conv2d:
            return false;
         default:
            output_idx = 1;
            break;
      }
   }

   for_each_consumer(impl, output_idx) {
      if (!check_dead_transposes(impl, instr, first_to_last, candidates))
         return false;
   }

   return true;
}

bool
etna_dead_transposes(nir_shader *psubgraph, struct etna_ml_subgraph *subgraph)
{
   bool progress = false;

   nir_function_impl *impl = nir_shader_get_entrypoint(psubgraph);
   for_each_transpose_safe(impl) {
      nir_intrinsic_instr *intr = nir_instr_as_intrinsic(instr);
      struct glsl_permutation perm = nir_intrinsic_permutation(intr);
      unsigned output_idx = tensor_idx_from_src(instr, 1);
      bool can_be_removed = true;
      bool first_to_last = perm.dims[0] == 0 &&
                           perm.dims[1] == 2 &&
                           perm.dims[2] == 3 &&
                           perm.dims[3] == 1;
      struct util_dynarray candidates = {0};
      util_dynarray_init(&candidates, NULL);
      for_each_consumer(impl, output_idx) {
         if (!check_dead_transposes(impl, instr, first_to_last, &candidates)) {
            can_be_removed = false;
            break;
         }
      }

      if (can_be_removed && util_dynarray_num_elements(&candidates, nir_instr *)) {
         // TODO: Remove this transpose and also the ones in the candidates array

         nir_def_rewrite_uses(intr->src[1].ssa, intr->src[0].ssa);
         nir_instr_remove(&intr->instr);

         util_dynarray_foreach(&candidates, nir_instr *, instr) {
            nir_intrinsic_instr *transpose = nir_instr_as_intrinsic(*instr);
            nir_def_rewrite_uses(transpose->src[1].ssa, transpose->src[0].ssa);
            nir_instr_remove(&transpose->instr);
         }
      }
      util_dynarray_fini(&candidates);
   }

   nir_progress(progress, impl, nir_metadata_none);

   return progress;
}

static bool
needs_reshuffle(struct etna_ml_subgraph *subgraph, nir_intrinsic_instr *intr)
{
   struct pipe_context *context = subgraph->base.context;
   struct etna_context *ctx = etna_context(context);
   unsigned nn_core_version = ctx->screen->specs.nn_core_version;
   bool has_stride = nir_intrinsic_stride_x(intr) > 1 || nir_intrinsic_stride_y(intr) > 1;
   bool pointwise = false; //poperation->conv.pointwise;
   unsigned input_width = etna_ml_get_tensor_desc(intr->src[0].ssa)->dims[1];

   if (!has_stride)
      return false;

   if (nn_core_version < 8)
      return !(nir_intrinsic_depthwise(intr) && (input_width > 5 || input_width < 3)) && !pointwise;
   else {
      unsigned input_channels = etna_ml_get_tensor_desc(intr->src[0].ssa)->dims[3];

      if (nir_intrinsic_depthwise(intr))
         return false;

      if (pointwise && input_width >= 3 && input_channels > 1)
         return false;

      if (pointwise && nir_intrinsic_padding(intr) == nir_conv_padding_same)
         return false;

      return true;
   }
}

bool
etna_lower_strided_conv(nir_shader *psubgraph, struct etna_ml_subgraph *subgraph)
{
   bool progress = false;

   nir_foreach_function_impl(impl, psubgraph) {
      nir_builder b = nir_builder_create(impl);
      bool func_progress = false;

      nir_foreach_block(block, impl) {
         nir_foreach_instr_safe(instr, block) {
            if (instr->type == nir_instr_type_intrinsic) {
               nir_intrinsic_instr *intr = nir_instr_as_intrinsic(instr);
               switch (intr->intrinsic) {
               case nir_intrinsic_conv2d: {
                  if (needs_reshuffle(subgraph, intr)) {
                     unsigned stride = nir_intrinsic_stride_x(intr);

                     b.cursor = nir_before_instr(instr);
                     unsigned tensor_idx = etna_ml_allocate_tensor(subgraph);
                     struct glsl_tensor_description desc = *etna_ml_get_tensor_desc(intr->src[0].ssa);
                     desc.dims[1] = DIV_ROUND_UP(desc.dims[1], stride);
                     desc.dims[2] = DIV_ROUND_UP(desc.dims[2], stride);
                     desc.dims[3] = desc.dims[3] * stride * stride;

                     const struct glsl_type *glsl_type = glsl_tensor_type(&desc);
                     nir_variable *var = nir_variable_create(b.shader, nir_var_tensor, glsl_type, "intermediate");
                     var->data.binding = tensor_idx;
                     var->data.driver_location = tensor_idx;

                     nir_deref_instr *ssa_val = nir_build_deref_var(&b, var);

                     nir_def *interm_tensor = &ssa_val->def;

                     nir_spatio_channel_restructuring(&b, intr->src[0].ssa, interm_tensor,
                                                      .stride_x = stride, .stride_y = stride,
                                                      .padding = nir_intrinsic_padding(intr),
                                                      .weight_x = etna_ml_get_tensor_desc(intr->src[1].ssa)->dims[1],
                                                      .weight_y = etna_ml_get_tensor_desc(intr->src[1].ssa)->dims[2]);
                     nir_src_rewrite(&intr->src[0], interm_tensor);

                     func_progress = true;

                     func_progress = true;
                  }

                  break;
               }
               default:
                  break;
               }
            }
         }
      }

      nir_progress(func_progress, impl, nir_metadata_none);

      progress |= func_progress;
   }

   return progress;
}
