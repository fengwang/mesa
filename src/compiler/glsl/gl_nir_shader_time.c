/*
 * Copyright © 2019 Igalia S.L.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the next
 * paragraph) shall be included in all copies or substantial portions of the
 * Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
 * IN THE SOFTWARE.
 */

#include "nir.h"
#include "nir_builder.h"
#include "gl_nir.h"

/*
 * This pass measures the time taken for each shader stage and stores it
 * on the SSBO with block_index 0.
 *
 * It is assumed that this SSBO block_index has been allocated properly
 * beforehand.
 */

bool
gl_nir_shader_time(nir_shader *shader)
{
   /* Get timestamp at the start/end of this shader stage
    * subtract and atomic add to ssbo */
   nir_function_impl *impl = nir_shader_get_entrypoint(shader);
   nir_builder b = nir_builder_at(nir_before_impl(impl));

   nir_def *start_def = nir_shader_clock(&b, SCOPE_DEVICE);
   nir_def *packed_start = nir_pack_64_2x32(&b, start_def);

   b = nir_builder_at(nir_after_impl(impl));
   nir_def *end_def = nir_shader_clock(&b, SCOPE_DEVICE);
   nir_def *packed_end = nir_pack_64_2x32(&b, end_def);

   nir_def *elapsed = nir_isub(&b, packed_end, packed_start);
   nir_def *ssbo = nir_imm_int(&b, 0);
   nir_ssbo_atomic(&b, 64, ssbo, nir_imm_int(&b, shader->info.stage * 8), elapsed, .atomic_op = nir_atomic_op_iadd);

   return nir_progress(true, impl, nir_metadata_control_flow);
}
