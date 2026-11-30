# Mesa `src/amd` file map

Inventory of 801 Git-tracked files in `/home/shahriyar/mesa/src/amd` (including headers, JSON, build files, tests, and data).

**Meaning of priority:** “Core” means useful or needed for the main RADV runtime path; “feature-specific” means needed for that feature, not for basic device startup. Build data/config can be required to build Mesa without being runtime code. “Outside RADV core” is another AMD library, not a RADV startup dependency.

This is a reading map, not a claim that every file in a category is called at runtime. RADV also depends on shared Mesa code outside `src/amd`.

## Suggested first path

1. `vulkan/radv_physical_device.c` — GPU discovery and properties.
2. `vulkan/radv_device.c` — logical-device setup.
3. `vulkan/radv_device_memory.c` and `vulkan/winsys/amdgpu/radv_amdgpu_bo.c` — memory and backing buffers.
4. `vulkan/radv_queue.c`, `vulkan/radv_cs.c`, and `vulkan/winsys/amdgpu/radv_amdgpu_cs.c` — queue submission.
5. For images, `vulkan/radv_image.c` → `vulkan/radv_formats.c` → `common/ac_surface.c` → `addrlib/`.
6. For shaders, follow `vulkan/radv_shader.c` into `compiler/` (ACO).

## File inventory by priority and category

### CORE — RADV AMDGPU winsys: buffers and command submission (7 files)

- `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.c`
- `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_bo.h`
- `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_cs.c`
- `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_cs.h`
- `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_winsys.c`
- `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_winsys.h`
- `src/amd/vulkan/winsys/amdgpu/radv_amdgpu_winsys_public.h`

### CORE — RADV Vulkan runtime: device, resource, pipeline, queue, and command handling (81 files)

- `src/amd/vulkan/.clang-format`
- `src/amd/vulkan/.editorconfig`
- `src/amd/vulkan/00-radv-defaults.conf`
- `src/amd/vulkan/radv_aco_shader_info.h`
- `src/amd/vulkan/radv_android.c`
- `src/amd/vulkan/radv_android.h`
- `src/amd/vulkan/radv_buffer.c`
- `src/amd/vulkan/radv_buffer.h`
- `src/amd/vulkan/radv_buffer_view.c`
- `src/amd/vulkan/radv_buffer_view.h`
- `src/amd/vulkan/radv_cmd_buffer.c`
- `src/amd/vulkan/radv_cmd_buffer.h`
- `src/amd/vulkan/radv_constants.h`
- `src/amd/vulkan/radv_cp_dma.c`
- `src/amd/vulkan/radv_cp_dma.h`
- `src/amd/vulkan/radv_cp_reg_shadowing.c`
- `src/amd/vulkan/radv_cp_reg_shadowing.h`
- `src/amd/vulkan/radv_cs.c`
- `src/amd/vulkan/radv_cs.h`
- `src/amd/vulkan/radv_descriptor_pool.c`
- `src/amd/vulkan/radv_descriptor_pool.h`
- `src/amd/vulkan/radv_descriptor_set.c`
- `src/amd/vulkan/radv_descriptor_set.h`
- `src/amd/vulkan/radv_descriptor_update_template.c`
- `src/amd/vulkan/radv_descriptor_update_template.h`
- `src/amd/vulkan/radv_descriptors.c`
- `src/amd/vulkan/radv_descriptors.h`
- `src/amd/vulkan/radv_device.c`
- `src/amd/vulkan/radv_device.h`
- `src/amd/vulkan/radv_device_memory.c`
- `src/amd/vulkan/radv_device_memory.h`
- `src/amd/vulkan/radv_event.c`
- `src/amd/vulkan/radv_event.h`
- `src/amd/vulkan/radv_formats.c`
- `src/amd/vulkan/radv_formats.h`
- `src/amd/vulkan/radv_host_image_copy.c`
- `src/amd/vulkan/radv_image.c`
- `src/amd/vulkan/radv_image.h`
- `src/amd/vulkan/radv_image_view.c`
- `src/amd/vulkan/radv_image_view.h`
- `src/amd/vulkan/radv_instance.c`
- `src/amd/vulkan/radv_instance.h`
- `src/amd/vulkan/radv_llvm_helper.cpp`
- `src/amd/vulkan/radv_llvm_helper.h`
- `src/amd/vulkan/radv_nir_to_llvm.c`
- `src/amd/vulkan/radv_nir_to_llvm.h`
- `src/amd/vulkan/radv_perfcounter.c`
- `src/amd/vulkan/radv_perfcounter.h`
- `src/amd/vulkan/radv_physical_device.c`
- `src/amd/vulkan/radv_physical_device.h`
- `src/amd/vulkan/radv_pipeline.c`
- `src/amd/vulkan/radv_pipeline.h`
- `src/amd/vulkan/radv_pipeline_binary.c`
- `src/amd/vulkan/radv_pipeline_binary.h`
- `src/amd/vulkan/radv_pipeline_cache.c`
- `src/amd/vulkan/radv_pipeline_cache.h`
- `src/amd/vulkan/radv_pipeline_compute.c`
- `src/amd/vulkan/radv_pipeline_compute.h`
- `src/amd/vulkan/radv_pipeline_graphics.c`
- `src/amd/vulkan/radv_pipeline_graphics.h`
- `src/amd/vulkan/radv_pipeline_layout.c`
- `src/amd/vulkan/radv_pipeline_layout.h`
- `src/amd/vulkan/radv_query.c`
- `src/amd/vulkan/radv_query.h`
- `src/amd/vulkan/radv_queue.c`
- `src/amd/vulkan/radv_queue.h`
- `src/amd/vulkan/radv_radeon_winsys.h`
- `src/amd/vulkan/radv_sampler.c`
- `src/amd/vulkan/radv_sampler.h`
- `src/amd/vulkan/radv_sdma.c`
- `src/amd/vulkan/radv_sdma.h`
- `src/amd/vulkan/radv_shader.c`
- `src/amd/vulkan/radv_shader.h`
- `src/amd/vulkan/radv_shader_args.c`
- `src/amd/vulkan/radv_shader_args.h`
- `src/amd/vulkan/radv_shader_info.c`
- `src/amd/vulkan/radv_shader_info.h`
- `src/amd/vulkan/radv_shader_object.c`
- `src/amd/vulkan/radv_shader_object.h`
- `src/amd/vulkan/radv_wsi.c`
- `src/amd/vulkan/radv_wsi.h`

### CORE SUPPORT — Shared AMD device, hardware, and utility code (93 files)

- `src/amd/common/.clang-format`
- `src/amd/common/ac_binary.c`
- `src/amd/common/ac_binary.h`
- `src/amd/common/ac_cmdbuf.c`
- `src/amd/common/ac_cmdbuf.h`
- `src/amd/common/ac_cmdbuf_base.h`
- `src/amd/common/ac_cmdbuf_cp.c`
- `src/amd/common/ac_cmdbuf_cp.h`
- `src/amd/common/ac_cmdbuf_sdma.c`
- `src/amd/common/ac_cmdbuf_sdma.h`
- `src/amd/common/ac_cmdbuf_video.c`
- `src/amd/common/ac_cmdbuf_video.h`
- `src/amd/common/ac_debug.c`
- `src/amd/common/ac_debug.h`
- `src/amd/common/ac_descriptors.c`
- `src/amd/common/ac_descriptors.h`
- `src/amd/common/ac_drm_fourcc.h`
- `src/amd/common/ac_formats.c`
- `src/amd/common/ac_formats.h`
- `src/amd/common/ac_gather_context_rolls.c`
- `src/amd/common/ac_gpu_info.c`
- `src/amd/common/ac_gpu_info.h`
- `src/amd/common/ac_guardband.c`
- `src/amd/common/ac_guardband.h`
- `src/amd/common/ac_hw_stage.h`
- `src/amd/common/ac_ib_parser.c`
- `src/amd/common/ac_linux_drm.c`
- `src/amd/common/ac_linux_drm.h`
- `src/amd/common/ac_msgpack.c`
- `src/amd/common/ac_msgpack.h`
- `src/amd/common/ac_parse_ib.c`
- `src/amd/common/ac_perfcounter.c`
- `src/amd/common/ac_perfcounter.h`
- `src/amd/common/ac_perfcounter_gfx10.c`
- `src/amd/common/ac_perfcounter_gfx103.c`
- `src/amd/common/ac_perfcounter_gfx11.c`
- `src/amd/common/ac_perfcounter_gfx12.c`
- `src/amd/common/ac_pm4.c`
- `src/amd/common/ac_pm4.h`
- `src/amd/common/ac_rgp.c`
- `src/amd/common/ac_rgp.h`
- `src/amd/common/ac_rgp_elf_object_pack.c`
- `src/amd/common/ac_rtld.c`
- `src/amd/common/ac_rtld.h`
- `src/amd/common/ac_shader_args.c`
- `src/amd/common/ac_shader_args.h`
- `src/amd/common/ac_shader_debug_info.h`
- `src/amd/common/ac_shader_util.c`
- `src/amd/common/ac_shader_util.h`
- `src/amd/common/ac_shadowed_regs.c`
- `src/amd/common/ac_shadowed_regs.h`
- `src/amd/common/ac_spm.c`
- `src/amd/common/ac_spm.h`
- `src/amd/common/ac_spm_config.c`
- `src/amd/common/ac_spm_config.h`
- `src/amd/common/ac_sqtt.c`
- `src/amd/common/ac_sqtt.h`
- `src/amd/common/ac_surface.c`
- `src/amd/common/ac_surface.h`
- `src/amd/common/ac_surface_meta_address_test.c`
- `src/amd/common/ac_surface_modifier_test.c`
- `src/amd/common/ac_surface_test.h`
- `src/amd/common/ac_uvd_dec.c`
- `src/amd/common/ac_uvd_dec.h`
- `src/amd/common/ac_vcn.c`
- `src/amd/common/ac_vcn.h`
- `src/amd/common/ac_vcn_av1_default.h`
- `src/amd/common/ac_vcn_dec.c`
- `src/amd/common/ac_vcn_dec.h`
- `src/amd/common/ac_vcn_enc.c`
- `src/amd/common/ac_vcn_enc.h`
- `src/amd/common/ac_vcn_enc_av1_default_cdf.h`
- `src/amd/common/ac_vcn_vp9_default.h`
- `src/amd/common/ac_video.c`
- `src/amd/common/ac_video.h`
- `src/amd/common/ac_video_dec.c`
- `src/amd/common/ac_video_dec.h`
- `src/amd/common/amd_family.c`
- `src/amd/common/amd_family.h`
- `src/amd/common/amdgpu_devices.c`
- `src/amd/common/amdgpu_devices.h`
- `src/amd/common/gfx10_format_table.h`
- `src/amd/common/gfx10_format_table.py`
- `src/amd/common/meson.build`
- `src/amd/common/sid.h`
- `src/amd/common/sid_tables.py`
- `src/amd/common/tools/ac_print_tiling_layouts.c`
- `src/amd/common/virtio/amdgpu_virtio.c`
- `src/amd/common/virtio/amdgpu_virtio.h`
- `src/amd/common/virtio/amdgpu_virtio_bo.c`
- `src/amd/common/virtio/amdgpu_virtio_device.c`
- `src/amd/common/virtio/amdgpu_virtio_private.h`
- `src/amd/common/virtio/amdgpu_virtio_proto.h`

### CORE DATA — GPU packet definitions (5 files)

- `src/amd/packets/cp_pm4_table_data_gfx11.json`
- `src/amd/packets/cp_pm4_table_data_gfx12.json`
- `src/amd/packets/parse_cp_pm4_table_data_json.py`
- `src/amd/packets/pm4_it_opcodes_gfx11.h`
- `src/amd/packets/pm4_it_opcodes_gfx12.h`

### CORE FOR SHADERS — ACO shader compiler (57 files)

- `src/amd/compiler/.clang-format`
- `src/amd/compiler/README-ISA.md`
- `src/amd/compiler/README.md`
- `src/amd/compiler/aco_assembler.cpp`
- `src/amd/compiler/aco_builder_h.py`
- `src/amd/compiler/aco_dead_code_analysis.cpp`
- `src/amd/compiler/aco_dominance.cpp`
- `src/amd/compiler/aco_form_hard_clauses.cpp`
- `src/amd/compiler/aco_insert_NOPs.cpp`
- `src/amd/compiler/aco_insert_delay_alu.cpp`
- `src/amd/compiler/aco_insert_exec_mask.cpp`
- `src/amd/compiler/aco_insert_fp_mode.cpp`
- `src/amd/compiler/aco_insert_waitcnt.cpp`
- `src/amd/compiler/aco_interface.cpp`
- `src/amd/compiler/aco_interface.h`
- `src/amd/compiler/aco_ir.cpp`
- `src/amd/compiler/aco_ir.h`
- `src/amd/compiler/aco_live_var_analysis.cpp`
- `src/amd/compiler/aco_lower_branches.cpp`
- `src/amd/compiler/aco_lower_phis.cpp`
- `src/amd/compiler/aco_lower_subdword.cpp`
- `src/amd/compiler/aco_lower_to_cssa.cpp`
- `src/amd/compiler/aco_lower_to_hw_instr.cpp`
- `src/amd/compiler/aco_nir_call_attribs.h`
- `src/amd/compiler/aco_opcodes.py`
- `src/amd/compiler/aco_opcodes_cpp.py`
- `src/amd/compiler/aco_opcodes_h.py`
- `src/amd/compiler/aco_opt_value_numbering.cpp`
- `src/amd/compiler/aco_optimizer.cpp`
- `src/amd/compiler/aco_optimizer_postRA.cpp`
- `src/amd/compiler/aco_print_asm.cpp`
- `src/amd/compiler/aco_print_ir.cpp`
- `src/amd/compiler/aco_reduce_assign.cpp`
- `src/amd/compiler/aco_register_allocation.cpp`
- `src/amd/compiler/aco_reindex_ssa.cpp`
- `src/amd/compiler/aco_repair_ssa.cpp`
- `src/amd/compiler/aco_scheduler.cpp`
- `src/amd/compiler/aco_scheduler_ilp.cpp`
- `src/amd/compiler/aco_shader_info.h`
- `src/amd/compiler/aco_spill.cpp`
- `src/amd/compiler/aco_spill_preserved.cpp`
- `src/amd/compiler/aco_ssa_elimination.cpp`
- `src/amd/compiler/aco_statistics.cpp`
- `src/amd/compiler/aco_util.h`
- `src/amd/compiler/aco_validate.cpp`
- `src/amd/compiler/instruction_selection/aco_instruction_selection.h`
- `src/amd/compiler/instruction_selection/aco_isel_cfg.cpp`
- `src/amd/compiler/instruction_selection/aco_isel_helpers.cpp`
- `src/amd/compiler/instruction_selection/aco_isel_setup.cpp`
- `src/amd/compiler/instruction_selection/aco_select_nir.cpp`
- `src/amd/compiler/instruction_selection/aco_select_nir_alu.cpp`
- `src/amd/compiler/instruction_selection/aco_select_nir_intrinsics.cpp`
- `src/amd/compiler/instruction_selection/aco_select_ps_epilog.cpp`
- `src/amd/compiler/instruction_selection/aco_select_ps_prolog.cpp`
- `src/amd/compiler/instruction_selection/aco_select_trap_handler.cpp`
- `src/amd/compiler/instruction_selection/aco_select_vs_prolog.cpp`
- `src/amd/compiler/meson.build`

### CORE FOR SHADERS — RADV shader lowering and NIR transforms (35 files)

- `src/amd/vulkan/nir/radv_meta_nir.c`
- `src/amd/vulkan/nir/radv_meta_nir.h`
- `src/amd/vulkan/nir/radv_nir.h`
- `src/amd/vulkan/nir/radv_nir_export_multiview.c`
- `src/amd/vulkan/nir/radv_nir_lower_abi.c`
- `src/amd/vulkan/nir/radv_nir_lower_call_abi.c`
- `src/amd/vulkan/nir/radv_nir_lower_cooperative_matrix.c`
- `src/amd/vulkan/nir/radv_nir_lower_descriptors.c`
- `src/amd/vulkan/nir/radv_nir_lower_fs_barycentric.c`
- `src/amd/vulkan/nir/radv_nir_lower_fs_intrinsics.c`
- `src/amd/vulkan/nir/radv_nir_lower_hit_attrib_derefs.c`
- `src/amd/vulkan/nir/radv_nir_lower_immediate_samplers.c`
- `src/amd/vulkan/nir/radv_nir_lower_intrinsics_early.c`
- `src/amd/vulkan/nir/radv_nir_lower_io.c`
- `src/amd/vulkan/nir/radv_nir_lower_opt_fs_frag_pos.c`
- `src/amd/vulkan/nir/radv_nir_lower_primitive_shading_rate.c`
- `src/amd/vulkan/nir/radv_nir_lower_printf.c`
- `src/amd/vulkan/nir/radv_nir_lower_ray_queries.c`
- `src/amd/vulkan/nir/radv_nir_lower_vs_inputs.c`
- `src/amd/vulkan/nir/radv_nir_opt_fs_builtins.c`
- `src/amd/vulkan/nir/radv_nir_opt_tid_function.c`
- `src/amd/vulkan/nir/radv_nir_remap_color_attachment.c`
- `src/amd/vulkan/nir/radv_nir_rt_common.c`
- `src/amd/vulkan/nir/radv_nir_rt_common.h`
- `src/amd/vulkan/nir/radv_nir_rt_stage_common.c`
- `src/amd/vulkan/nir/radv_nir_rt_stage_common.h`
- `src/amd/vulkan/nir/radv_nir_rt_stage_cps.c`
- `src/amd/vulkan/nir/radv_nir_rt_stage_cps.h`
- `src/amd/vulkan/nir/radv_nir_rt_stage_functions.c`
- `src/amd/vulkan/nir/radv_nir_rt_stage_functions.h`
- `src/amd/vulkan/nir/radv_nir_rt_stage_monolithic.c`
- `src/amd/vulkan/nir/radv_nir_rt_stage_monolithic.h`
- `src/amd/vulkan/nir/radv_nir_rt_traversal_shader.c`
- `src/amd/vulkan/nir/radv_nir_rt_traversal_shader.h`
- `src/amd/vulkan/nir/radv_nir_trim_fs_color_exports.c`

### FEATURE CORE — Image layout, tiling, and address calculations (45 files)

- `src/amd/addrlib/inc/addrinterface.h`
- `src/amd/addrlib/inc/addrtypes.h`
- `src/amd/addrlib/meson.build`
- `src/amd/addrlib/src/addrinterface.cpp`
- `src/amd/addrlib/src/amdgpu_asic_addr.h`
- `src/amd/addrlib/src/chip/gfx10/gfx10_gb_reg.h`
- `src/amd/addrlib/src/chip/gfx11/gfx11_gb_reg.h`
- `src/amd/addrlib/src/chip/gfx12/gfx12_gb_reg.h`
- `src/amd/addrlib/src/chip/gfx9/gfx9_gb_reg.h`
- `src/amd/addrlib/src/chip/r800/si_gb_reg.h`
- `src/amd/addrlib/src/core/addrcommon.h`
- `src/amd/addrlib/src/core/addrelemlib.cpp`
- `src/amd/addrlib/src/core/addrelemlib.h`
- `src/amd/addrlib/src/core/addrlib.cpp`
- `src/amd/addrlib/src/core/addrlib.h`
- `src/amd/addrlib/src/core/addrlib1.cpp`
- `src/amd/addrlib/src/core/addrlib1.h`
- `src/amd/addrlib/src/core/addrlib2.cpp`
- `src/amd/addrlib/src/core/addrlib2.h`
- `src/amd/addrlib/src/core/addrlib3.cpp`
- `src/amd/addrlib/src/core/addrlib3.h`
- `src/amd/addrlib/src/core/addrobject.cpp`
- `src/amd/addrlib/src/core/addrobject.h`
- `src/amd/addrlib/src/core/addrswizzler.cpp`
- `src/amd/addrlib/src/core/addrswizzler.h`
- `src/amd/addrlib/src/core/addrswizzlersimd.h`
- `src/amd/addrlib/src/core/coord.cpp`
- `src/amd/addrlib/src/core/coord.h`
- `src/amd/addrlib/src/gfx10/gfx10SwizzlePattern.h`
- `src/amd/addrlib/src/gfx10/gfx10addrlib.cpp`
- `src/amd/addrlib/src/gfx10/gfx10addrlib.h`
- `src/amd/addrlib/src/gfx11/gfx11SwizzlePattern.h`
- `src/amd/addrlib/src/gfx11/gfx11addrlib.cpp`
- `src/amd/addrlib/src/gfx11/gfx11addrlib.h`
- `src/amd/addrlib/src/gfx12/gfx12SwizzlePattern.h`
- `src/amd/addrlib/src/gfx12/gfx12addrlib.cpp`
- `src/amd/addrlib/src/gfx12/gfx12addrlib.h`
- `src/amd/addrlib/src/gfx9/gfx9addrlib.cpp`
- `src/amd/addrlib/src/gfx9/gfx9addrlib.h`
- `src/amd/addrlib/src/r800/ciaddrlib.cpp`
- `src/amd/addrlib/src/r800/ciaddrlib.h`
- `src/amd/addrlib/src/r800/egbaddrlib.cpp`
- `src/amd/addrlib/src/r800/egbaddrlib.h`
- `src/amd/addrlib/src/r800/siaddrlib.cpp`
- `src/amd/addrlib/src/r800/siaddrlib.h`

### FEATURE CORE — Internal helper operations for Vulkan commands (22 files)

- `src/amd/vulkan/meta/radv_meta.c`
- `src/amd/vulkan/meta/radv_meta.h`
- `src/amd/vulkan/meta/radv_meta_astc_decode.c`
- `src/amd/vulkan/meta/radv_meta_blit.c`
- `src/amd/vulkan/meta/radv_meta_blit2d.c`
- `src/amd/vulkan/meta/radv_meta_buffer.c`
- `src/amd/vulkan/meta/radv_meta_bufimage.c`
- `src/amd/vulkan/meta/radv_meta_clear.c`
- `src/amd/vulkan/meta/radv_meta_clear_hiz.c`
- `src/amd/vulkan/meta/radv_meta_copy.c`
- `src/amd/vulkan/meta/radv_meta_copy_indirect_cs.c`
- `src/amd/vulkan/meta/radv_meta_copy_indirect_fs.c`
- `src/amd/vulkan/meta/radv_meta_copy_vrs_htile.c`
- `src/amd/vulkan/meta/radv_meta_dcc_retile.c`
- `src/amd/vulkan/meta/radv_meta_decompress.c`
- `src/amd/vulkan/meta/radv_meta_etc_decode.c`
- `src/amd/vulkan/meta/radv_meta_fast_clear.c`
- `src/amd/vulkan/meta/radv_meta_fmask_copy.c`
- `src/amd/vulkan/meta/radv_meta_fmask_expand.c`
- `src/amd/vulkan/meta/radv_meta_resolve.c`
- `src/amd/vulkan/meta/radv_meta_resolve_cs.c`
- `src/amd/vulkan/meta/radv_meta_resolve_fs.c`

### FEATURE CORE — Shared AMD shader compiler passes (37 files)

- `src/amd/common/nir/ac_nir.c`
- `src/amd/common/nir/ac_nir.h`
- `src/amd/common/nir/ac_nir_assign_io_locations.c`
- `src/amd/common/nir/ac_nir_create_gs_copy_shader.c`
- `src/amd/common/nir/ac_nir_cull.c`
- `src/amd/common/nir/ac_nir_fixup_smem_loads_null_prt.c`
- `src/amd/common/nir/ac_nir_helpers.h`
- `src/amd/common/nir/ac_nir_lower_esgs_io_to_mem.c`
- `src/amd/common/nir/ac_nir_lower_global_access.c`
- `src/amd/common/nir/ac_nir_lower_image_opcodes_cdna.c`
- `src/amd/common/nir/ac_nir_lower_image_tex.c`
- `src/amd/common/nir/ac_nir_lower_intrinsics_to_args.c`
- `src/amd/common/nir/ac_nir_lower_legacy_gs.c`
- `src/amd/common/nir/ac_nir_lower_legacy_vs.c`
- `src/amd/common/nir/ac_nir_lower_mem_access_bit_sizes.c`
- `src/amd/common/nir/ac_nir_lower_ngg.c`
- `src/amd/common/nir/ac_nir_lower_ngg_gs.c`
- `src/amd/common/nir/ac_nir_lower_ngg_mesh.c`
- `src/amd/common/nir/ac_nir_lower_ps_early.c`
- `src/amd/common/nir/ac_nir_lower_ps_late.c`
- `src/amd/common/nir/ac_nir_lower_resinfo.c`
- `src/amd/common/nir/ac_nir_lower_sample_mask_in.c`
- `src/amd/common/nir/ac_nir_lower_taskmesh_io_to_mem.c`
- `src/amd/common/nir/ac_nir_lower_tess_io_to_mem.c`
- `src/amd/common/nir/ac_nir_lower_tex_coords.c`
- `src/amd/common/nir/ac_nir_meta.h`
- `src/amd/common/nir/ac_nir_meta_cs_blit.c`
- `src/amd/common/nir/ac_nir_meta_cs_clear_copy_buffer.c`
- `src/amd/common/nir/ac_nir_meta_ps_resolve.c`
- `src/amd/common/nir/ac_nir_opt_flip_if_for_mem_loads.c`
- `src/amd/common/nir/ac_nir_opt_outputs.c`
- `src/amd/common/nir/ac_nir_opt_shared_append.c`
- `src/amd/common/nir/ac_nir_prerast_utils.c`
- `src/amd/common/nir/ac_nir_surface.c`
- `src/amd/common/nir/ac_nir_surface.h`
- `src/amd/common/nir/tests/ac_nir_lower_mem_access_test.cpp`
- `src/amd/common/nir/tests/ac_nir_lower_tex_coords_test.cpp`

### FEATURE-SPECIFIC — Device-generated commands (2 files)

- `src/amd/vulkan/radv_dgc.c`
- `src/amd/vulkan/radv_dgc.h`

### FEATURE-SPECIFIC — Ray tracing (3 files)

- `src/amd/vulkan/radv_acceleration_structure.c`
- `src/amd/vulkan/radv_pipeline_rt.c`
- `src/amd/vulkan/radv_pipeline_rt.h`

### FEATURE-SPECIFIC — Ray-tracing acceleration-structure implementation (17 files)

- `src/amd/vulkan/bvh/.clang-format`
- `src/amd/vulkan/bvh/README.md`
- `src/amd/vulkan/bvh/bvh_defines.h`
- `src/amd/vulkan/bvh/bvh_helpers.h`
- `src/amd/vulkan/bvh/copy.comp`
- `src/amd/vulkan/bvh/copy_addrs.comp`
- `src/amd/vulkan/bvh/encode.comp`
- `src/amd/vulkan/bvh/encode.h`
- `src/amd/vulkan/bvh/encode_gfx12.comp`
- `src/amd/vulkan/bvh/encode_triangles_gfx12.comp`
- `src/amd/vulkan/bvh/header.comp`
- `src/amd/vulkan/bvh/invocation_cluster.h`
- `src/amd/vulkan/bvh/leaf.comp`
- `src/amd/vulkan/bvh/meson.build`
- `src/amd/vulkan/bvh/update.comp`
- `src/amd/vulkan/bvh/update.h`
- `src/amd/vulkan/bvh/update_gfx12.comp`

### FEATURE-SPECIFIC — Vulkan video support (3 files)

- `src/amd/vulkan/radv_video.c`
- `src/amd/vulkan/radv_video.h`
- `src/amd/vulkan/radv_video_enc.c`

### OPTIONAL — RADV diagnostic/auxiliary Vulkan layers (9 files)

- `src/amd/vulkan/layers/meson.build`
- `src/amd/vulkan/layers/radv_annotate_layer_gen.py`
- `src/amd/vulkan/layers/radv_app_workarounds.c`
- `src/amd/vulkan/layers/radv_app_workarounds.h`
- `src/amd/vulkan/layers/radv_ctx_roll_layer.c`
- `src/amd/vulkan/layers/radv_rmv_layer.c`
- `src/amd/vulkan/layers/radv_rra_layer.c`
- `src/amd/vulkan/layers/radv_sqtt_layer.c`
- `src/amd/vulkan/layers/radv_utrace_layer.c`

### ALTERNATE BACKEND — LLVM shader compiler backend (9 files)

- `src/amd/llvm/ac_llvm_build.c`
- `src/amd/llvm/ac_llvm_build.h`
- `src/amd/llvm/ac_llvm_helper.cpp`
- `src/amd/llvm/ac_llvm_util.c`
- `src/amd/llvm/ac_llvm_util.h`
- `src/amd/llvm/ac_nir_to_llvm.c`
- `src/amd/llvm/ac_nir_to_llvm.h`
- `src/amd/llvm/ac_shader_abi.h`
- `src/amd/llvm/meson.build`

### BUILD SUPPORT — Build configuration (1 files)

- `src/amd/meson.build`

### BUILD SUPPORT — Build or source-generation support (3 files)

- `src/amd/vulkan/meson.build`
- `src/amd/vulkan/radv_drirc_gen.py`
- `src/amd/vulkan/radv_tracepoints.py`

### BUILD DATA — Register database and header generators (22 files)

- `src/amd/registers/canonicalize.py`
- `src/amd/registers/gfx10-rsrc.json`
- `src/amd/registers/gfx10.json`
- `src/amd/registers/gfx103.json`
- `src/amd/registers/gfx11-rsrc.json`
- `src/amd/registers/gfx11.json`
- `src/amd/registers/gfx115.json`
- `src/amd/registers/gfx12-rsrc.json`
- `src/amd/registers/gfx12.json`
- `src/amd/registers/gfx6.json`
- `src/amd/registers/gfx7.json`
- `src/amd/registers/gfx8.json`
- `src/amd/registers/gfx81.json`
- `src/amd/registers/gfx9.json`
- `src/amd/registers/gfx940.json`
- `src/amd/registers/makeregheader.py`
- `src/amd/registers/mergedbs.py`
- `src/amd/registers/parse_kernel_headers.py`
- `src/amd/registers/parseheader.py`
- `src/amd/registers/pkt3.json`
- `src/amd/registers/regdb.py`
- `src/amd/registers/registers-manually-defined.json`

### NON-RUNTIME — ACO compiler tests (25 files)

- `src/amd/compiler/tests/README.md`
- `src/amd/compiler/tests/check_output.py`
- `src/amd/compiler/tests/framework.h`
- `src/amd/compiler/tests/glsl_scraper.py`
- `src/amd/compiler/tests/helpers.cpp`
- `src/amd/compiler/tests/helpers.h`
- `src/amd/compiler/tests/main.cpp`
- `src/amd/compiler/tests/meson.build`
- `src/amd/compiler/tests/test_assembler.cpp`
- `src/amd/compiler/tests/test_builder.cpp`
- `src/amd/compiler/tests/test_d3d11_derivs.cpp`
- `src/amd/compiler/tests/test_hard_clause.cpp`
- `src/amd/compiler/tests/test_insert_nops.cpp`
- `src/amd/compiler/tests/test_insert_waitcnt.cpp`
- `src/amd/compiler/tests/test_isel.cpp`
- `src/amd/compiler/tests/test_lower_branches.cpp`
- `src/amd/compiler/tests/test_lower_subdword.cpp`
- `src/amd/compiler/tests/test_optimizer.cpp`
- `src/amd/compiler/tests/test_optimizer_postRA.cpp`
- `src/amd/compiler/tests/test_reduce_assign.cpp`
- `src/amd/compiler/tests/test_regalloc.cpp`
- `src/amd/compiler/tests/test_scheduler.cpp`
- `src/amd/compiler/tests/test_sdwa.cpp`
- `src/amd/compiler/tests/test_tests.cpp`
- `src/amd/compiler/tests/test_to_hw_instr.cpp`

### NON-RUNTIME — CI and test-run configuration (100 files)

- `src/amd/ci/.gitattributes`
- `src/amd/ci/amd-raven-fails.txt`
- `src/amd/ci/angle-radv-stoney-fails.txt`
- `src/amd/ci/angle-radv-stoney-flakes.txt`
- `src/amd/ci/deqp-amd-raven-skqp.toml`
- `src/amd/ci/deqp-radeonsi-mendocino.toml`
- `src/amd/ci/deqp-radeonsi-raven-cdna.toml`
- `src/amd/ci/deqp-radeonsi-raven.toml`
- `src/amd/ci/deqp-radeonsi-stoney.toml`
- `src/amd/ci/deqp-radeonsi-vangogh.toml`
- `src/amd/ci/deqp-radv-fluster.toml`
- `src/amd/ci/deqp-radv-nightly.toml`
- `src/amd/ci/deqp-radv-stoney-angle-full.toml`
- `src/amd/ci/deqp-radv-stoney-angle.toml`
- `src/amd/ci/deqp-radv.toml`
- `src/amd/ci/deqp-vaapi.toml`
- `src/amd/ci/external/radv-bonaire-fails.txt`
- `src/amd/ci/external/radv-bonaire-skips.txt`
- `src/amd/ci/external/radv-fiji-fails.txt`
- `src/amd/ci/external/radv-kabini-fails.txt`
- `src/amd/ci/external/radv-kabini-flakes.txt`
- `src/amd/ci/external/radv-kabini-skips.txt`
- `src/amd/ci/external/radv-navi14-fails.txt`
- `src/amd/ci/external/radv-navi22-fails.txt`
- `src/amd/ci/external/radv-navi22-flakes.txt`
- `src/amd/ci/external/radv-pitcairn-fails.txt`
- `src/amd/ci/gitlab-ci-inc.yml`
- `src/amd/ci/gitlab-ci.yml`
- `src/amd/ci/radeonsi-mendocino-fails.txt`
- `src/amd/ci/radeonsi-mendocino-flakes.txt`
- `src/amd/ci/radeonsi-mendocino-skips.txt`
- `src/amd/ci/radeonsi-raven-cdna-fails.txt`
- `src/amd/ci/radeonsi-raven-cdna-skips.txt`
- `src/amd/ci/radeonsi-raven-fails.txt`
- `src/amd/ci/radeonsi-raven-flakes.txt`
- `src/amd/ci/radeonsi-raven-fluster-flakes.txt`
- `src/amd/ci/radeonsi-raven-skips.txt`
- `src/amd/ci/radeonsi-raven-slow-skips.txt`
- `src/amd/ci/radeonsi-raven-va-fails.txt`
- `src/amd/ci/radeonsi-raven-va-skips.txt`
- `src/amd/ci/radeonsi-stoney-fails.txt`
- `src/amd/ci/radeonsi-stoney-flakes.txt`
- `src/amd/ci/radeonsi-stoney-skips.txt`
- `src/amd/ci/radeonsi-vangogh-fails.txt`
- `src/amd/ci/radeonsi-vangogh-flakes.txt`
- `src/amd/ci/radeonsi-vangogh-skips.txt`
- `src/amd/ci/radv-cezanne-fails.txt`
- `src/amd/ci/radv-cezanne-flakes.txt`
- `src/amd/ci/radv-cezanne-skips.txt`
- `src/amd/ci/radv-fails.txt`
- `src/amd/ci/radv-gfx1201-fails.txt`
- `src/amd/ci/radv-gfx1201-flakes.txt`
- `src/amd/ci/radv-gfx1201-skips.txt`
- `src/amd/ci/radv-hawaii-fails.txt`
- `src/amd/ci/radv-hawaii-flakes.txt`
- `src/amd/ci/radv-hawaii-vkd3d-fails.txt`
- `src/amd/ci/radv-navi10-fails.txt`
- `src/amd/ci/radv-navi10-flakes.txt`
- `src/amd/ci/radv-navi10-vkd3d-fails.txt`
- `src/amd/ci/radv-navi21-fails.txt`
- `src/amd/ci/radv-navi21-flakes.txt`
- `src/amd/ci/radv-navi21-skips.txt`
- `src/amd/ci/radv-navi21-vkd3d-fails.txt`
- `src/amd/ci/radv-navi21-vkd3d-flakes.txt`
- `src/amd/ci/radv-navi31-fails.txt`
- `src/amd/ci/radv-navi31-flakes.txt`
- `src/amd/ci/radv-navi31-skips.txt`
- `src/amd/ci/radv-polaris10-fails.txt`
- `src/amd/ci/radv-polaris10-flakes.txt`
- `src/amd/ci/radv-polaris10-vkd3d-fails.txt`
- `src/amd/ci/radv-raphael-fails.txt`
- `src/amd/ci/radv-raphael-flakes.txt`
- `src/amd/ci/radv-raphael-vkd3d-fails.txt`
- `src/amd/ci/radv-raven-fails.txt`
- `src/amd/ci/radv-raven-flakes.txt`
- `src/amd/ci/radv-raven-vkd3d-fails.txt`
- `src/amd/ci/radv-renoir-fails.txt`
- `src/amd/ci/radv-renoir-flakes.txt`
- `src/amd/ci/radv-renoir-vkd3d-fails.txt`
- `src/amd/ci/radv-renoir-vkd3d-flakes.txt`
- `src/amd/ci/radv-single-thread.txt`
- `src/amd/ci/radv-skips.txt`
- `src/amd/ci/radv-slow-skips.txt`
- `src/amd/ci/radv-stoney-fails.txt`
- `src/amd/ci/radv-stoney-flakes.txt`
- `src/amd/ci/radv-tahiti-fails.txt`
- `src/amd/ci/radv-tahiti-flakes.txt`
- `src/amd/ci/radv-tahiti-skips.txt`
- `src/amd/ci/radv-tahiti-vkd3d-fails.txt`
- `src/amd/ci/radv-tahiti-vkd3d-flakes.txt`
- `src/amd/ci/radv-tahiti-vkd3d-skips.txt`
- `src/amd/ci/radv-vangogh-fails.txt`
- `src/amd/ci/radv-vangogh-flakes.txt`
- `src/amd/ci/radv-vangogh-vkd3d-fails.txt`
- `src/amd/ci/radv-vangogh-vkd3d-flakes.txt`
- `src/amd/ci/radv-vega10-fails.txt`
- `src/amd/ci/radv-vega10-flakes.txt`
- `src/amd/ci/radv-vega10-vkd3d-fails.txt`
- `src/amd/ci/traces-amd-restricted.toml`
- `src/amd/ci/traces-amd.yml`

### NON-RUNTIME — DRM shim for development/testing (6 files)

- `src/amd/drm-shim/README.md`
- `src/amd/drm-shim/amdgpu_dump_states.c`
- `src/amd/drm-shim/amdgpu_noop_drm_shim.c`
- `src/amd/drm-shim/amdgpu_noop_drm_shim.h`
- `src/amd/drm-shim/meson.build`
- `src/amd/drm-shim/radeon_noop_drm_shim.c`

### NON-RUNTIME — RADV debugging and developer tools (18 files)

- `src/amd/vulkan/tools/radv_check_va.py`
- `src/amd/vulkan/tools/radv_debug.c`
- `src/amd/vulkan/tools/radv_debug.h`
- `src/amd/vulkan/tools/radv_debug_hang.c`
- `src/amd/vulkan/tools/radv_debug_hang.h`
- `src/amd/vulkan/tools/radv_debug_nir.c`
- `src/amd/vulkan/tools/radv_debug_nir.h`
- `src/amd/vulkan/tools/radv_gamma.h`
- `src/amd/vulkan/tools/radv_rmv.c`
- `src/amd/vulkan/tools/radv_rmv.h`
- `src/amd/vulkan/tools/radv_rra.c`
- `src/amd/vulkan/tools/radv_rra.h`
- `src/amd/vulkan/tools/radv_rra_gfx10_3.c`
- `src/amd/vulkan/tools/radv_rra_gfx12.c`
- `src/amd/vulkan/tools/radv_spm.c`
- `src/amd/vulkan/tools/radv_spm.h`
- `src/amd/vulkan/tools/radv_sqtt.c`
- `src/amd/vulkan/tools/radv_sqtt.h`

### NON-RUNTIME — RADV tests (5 files)

- `src/amd/vulkan/tests/drirc.cpp`
- `src/amd/vulkan/tests/helpers.cpp`
- `src/amd/vulkan/tests/helpers.h`
- `src/amd/vulkan/tests/misc.cpp`
- `src/amd/vulkan/tests/radv_nir_lower_hit_attrib_derefs_tests.cpp`

### OUTSIDE RADV CORE — AMD graphics/media helper library (26 files)

- `src/amd/gmlib/README.md`
- `src/amd/gmlib/ToneMapGenerator/inc/ToneMapGenerator.h`
- `src/amd/gmlib/ToneMapGenerator/inc/ToneMapTypes.h`
- `src/amd/gmlib/ToneMapGenerator/src/inc/AGMGenerator.h`
- `src/amd/gmlib/ToneMapGenerator/src/inc/CSCGenerator.h`
- `src/amd/gmlib/ToneMapGenerator/src/src/AGMGenerator.c`
- `src/amd/gmlib/ToneMapGenerator/src/src/ToneMapGenerator.c`
- `src/amd/gmlib/gm/cs_funcs.c`
- `src/amd/gmlib/gm/cs_funcs.h`
- `src/amd/gmlib/gm/csc_api_funcs.c`
- `src/amd/gmlib/gm/csc_api_funcs.h`
- `src/amd/gmlib/gm/csc_funcs.c`
- `src/amd/gmlib/gm/csc_funcs.h`
- `src/amd/gmlib/gm/cvd_api_funcs.c`
- `src/amd/gmlib/gm/cvd_api_funcs.h`
- `src/amd/gmlib/gm/cvd_funcs.c`
- `src/amd/gmlib/gm/cvd_funcs.h`
- `src/amd/gmlib/gm/gm_api_funcs.c`
- `src/amd/gmlib/gm/gm_api_funcs.h`
- `src/amd/gmlib/gm/gm_funcs.c`
- `src/amd/gmlib/gm/gm_funcs.h`
- `src/amd/gmlib/gm/mat_funcs.c`
- `src/amd/gmlib/gm/mat_funcs.h`
- `src/amd/gmlib/meson.build`
- `src/amd/gmlib/tonemap_adaptor.c`
- `src/amd/gmlib/tonemap_adaptor.h`

### OUTSIDE RADV CORE — Image-filter helper library (5 files)

- `src/amd/lanczoslib/lanczosFilter/src/lanczosFilterGenerator.cpp`
- `src/amd/lanczoslib/lanczosFilter/src/lanczosFilterGenerator.h`
- `src/amd/lanczoslib/lanczos_adaptor.cpp`
- `src/amd/lanczoslib/lanczos_adaptor.h`
- `src/amd/lanczoslib/meson.build`

### OUTSIDE RADV CORE — Video processing engine library (165 files)

- `src/amd/vpelib/README.md`
- `src/amd/vpelib/asset/VPE10Diagram.png`
- `src/amd/vpelib/asset/VPE11Diagram.png`
- `src/amd/vpelib/asset/vpe_components.png`
- `src/amd/vpelib/docs/VPEDoxy.in`
- `src/amd/vpelib/inc/vpe_hw_types.h`
- `src/amd/vpelib/inc/vpe_types.h`
- `src/amd/vpelib/inc/vpe_version.h`
- `src/amd/vpelib/inc/vpelib.h`
- `src/amd/vpelib/meson.build`
- `src/amd/vpelib/src/chip/vpe10/inc/asic/bringup_vpe_6_1_0_default.h`
- `src/amd/vpelib/src/chip/vpe10/inc/asic/bringup_vpe_6_1_0_offset.h`
- `src/amd/vpelib/src/chip/vpe10/inc/asic/bringup_vpe_6_1_0_sh_mask.h`
- `src/amd/vpelib/src/chip/vpe10/inc/asic/vpe_1_0_offset.h`
- `src/amd/vpelib/src/chip/vpe10/inc/vpe10_background.h`
- `src/amd/vpelib/src/chip/vpe10/inc/vpe10_cdc_be.h`
- `src/amd/vpelib/src/chip/vpe10/inc/vpe10_cdc_fe.h`
- `src/amd/vpelib/src/chip/vpe10/inc/vpe10_cm_common.h`
- `src/amd/vpelib/src/chip/vpe10/inc/vpe10_cmd_builder.h`
- `src/amd/vpelib/src/chip/vpe10/inc/vpe10_command.h`
- `src/amd/vpelib/src/chip/vpe10/inc/vpe10_config_writer.h`
- `src/amd/vpelib/src/chip/vpe10/inc/vpe10_dpp.h`
- `src/amd/vpelib/src/chip/vpe10/inc/vpe10_mpc.h`
- `src/amd/vpelib/src/chip/vpe10/inc/vpe10_opp.h`
- `src/amd/vpelib/src/chip/vpe10/inc/vpe10_plane_desc_writer.h`
- `src/amd/vpelib/src/chip/vpe10/inc/vpe10_resource.h`
- `src/amd/vpelib/src/chip/vpe10/inc/vpe10_vpe_desc_writer.h`
- `src/amd/vpelib/src/chip/vpe10/inc/vpe10_vpec.h`
- `src/amd/vpelib/src/chip/vpe10/vpe10_background.c`
- `src/amd/vpelib/src/chip/vpe10/vpe10_cdc_be.c`
- `src/amd/vpelib/src/chip/vpe10/vpe10_cdc_fe.c`
- `src/amd/vpelib/src/chip/vpe10/vpe10_cm_common.c`
- `src/amd/vpelib/src/chip/vpe10/vpe10_cmd_builder.c`
- `src/amd/vpelib/src/chip/vpe10/vpe10_config_writer.c`
- `src/amd/vpelib/src/chip/vpe10/vpe10_dpp.c`
- `src/amd/vpelib/src/chip/vpe10/vpe10_dpp_cm.c`
- `src/amd/vpelib/src/chip/vpe10/vpe10_dpp_dscl.c`
- `src/amd/vpelib/src/chip/vpe10/vpe10_mpc.c`
- `src/amd/vpelib/src/chip/vpe10/vpe10_opp.c`
- `src/amd/vpelib/src/chip/vpe10/vpe10_plane_desc_writer.c`
- `src/amd/vpelib/src/chip/vpe10/vpe10_resource.c`
- `src/amd/vpelib/src/chip/vpe10/vpe10_vpe_desc_writer.c`
- `src/amd/vpelib/src/chip/vpe10/vpe10_vpec.c`
- `src/amd/vpelib/src/chip/vpe11/inc/vpe11_cmd_builder.h`
- `src/amd/vpelib/src/chip/vpe11/inc/vpe11_command.h`
- `src/amd/vpelib/src/chip/vpe11/inc/vpe11_resource.h`
- `src/amd/vpelib/src/chip/vpe11/inc/vpe11_vpe_desc_writer.h`
- `src/amd/vpelib/src/chip/vpe11/vpe11_cmd_builder.c`
- `src/amd/vpelib/src/chip/vpe11/vpe11_resource.c`
- `src/amd/vpelib/src/chip/vpe11/vpe11_vpe_desc_writer.c`
- `src/amd/vpelib/src/chip/vpe20/inc/asic/chip_default.h`
- `src/amd/vpelib/src/chip/vpe20/inc/asic/chip_mask.h`
- `src/amd/vpelib/src/chip/vpe20/inc/asic/chip_offset.h`
- `src/amd/vpelib/src/chip/vpe20/inc/asic/chip_shift.h`
- `src/amd/vpelib/src/chip/vpe20/inc/vpe20_cdc_be.h`
- `src/amd/vpelib/src/chip/vpe20/inc/vpe20_cdc_fe.h`
- `src/amd/vpelib/src/chip/vpe20/inc/vpe20_cm_common.h`
- `src/amd/vpelib/src/chip/vpe20/inc/vpe20_cmd_builder.h`
- `src/amd/vpelib/src/chip/vpe20/inc/vpe20_command.h`
- `src/amd/vpelib/src/chip/vpe20/inc/vpe20_config_writer.h`
- `src/amd/vpelib/src/chip/vpe20/inc/vpe20_dpp.h`
- `src/amd/vpelib/src/chip/vpe20/inc/vpe20_mpc.h`
- `src/amd/vpelib/src/chip/vpe20/inc/vpe20_opp.h`
- `src/amd/vpelib/src/chip/vpe20/inc/vpe20_plane_desc_writer.h`
- `src/amd/vpelib/src/chip/vpe20/inc/vpe20_resource.h`
- `src/amd/vpelib/src/chip/vpe20/inc/vpe20_vpe_desc_writer.h`
- `src/amd/vpelib/src/chip/vpe20/vpe20_cdc_be.c`
- `src/amd/vpelib/src/chip/vpe20/vpe20_cdc_fe.c`
- `src/amd/vpelib/src/chip/vpe20/vpe20_cmd_builder.c`
- `src/amd/vpelib/src/chip/vpe20/vpe20_config_writer.c`
- `src/amd/vpelib/src/chip/vpe20/vpe20_dpp.c`
- `src/amd/vpelib/src/chip/vpe20/vpe20_dpp_cm.c`
- `src/amd/vpelib/src/chip/vpe20/vpe20_dpp_dscl.c`
- `src/amd/vpelib/src/chip/vpe20/vpe20_mpc.c`
- `src/amd/vpelib/src/chip/vpe20/vpe20_opp.c`
- `src/amd/vpelib/src/chip/vpe20/vpe20_plane_desc_writer.c`
- `src/amd/vpelib/src/chip/vpe20/vpe20_resource.c`
- `src/amd/vpelib/src/chip/vpe20/vpe20_vpe_desc_writer.c`
- `src/amd/vpelib/src/chip/vpe22/inc/asic/chip_default.h`
- `src/amd/vpelib/src/chip/vpe22/inc/asic/chip_mask.h`
- `src/amd/vpelib/src/chip/vpe22/inc/asic/chip_offset.h`
- `src/amd/vpelib/src/chip/vpe22/inc/asic/chip_shift.h`
- `src/amd/vpelib/src/chip/vpe22/inc/vpe22_resource.h`
- `src/amd/vpelib/src/chip/vpe22/vpe22_resource.c`
- `src/amd/vpelib/src/core/3dlut_builder.c`
- `src/amd/vpelib/src/core/background.c`
- `src/amd/vpelib/src/core/color.c`
- `src/amd/vpelib/src/core/color_bg.c`
- `src/amd/vpelib/src/core/color_cs.c`
- `src/amd/vpelib/src/core/color_gamma.c`
- `src/amd/vpelib/src/core/color_gamut.c`
- `src/amd/vpelib/src/core/color_table.c`
- `src/amd/vpelib/src/core/color_test_values.c`
- `src/amd/vpelib/src/core/common.c`
- `src/amd/vpelib/src/core/config_writer.c`
- `src/amd/vpelib/src/core/geometric_scaling.c`
- `src/amd/vpelib/src/core/inc/3dlut_builder.h`
- `src/amd/vpelib/src/core/inc/background.h`
- `src/amd/vpelib/src/core/inc/cdc.h`
- `src/amd/vpelib/src/core/inc/cmd_builder.h`
- `src/amd/vpelib/src/core/inc/color.h`
- `src/amd/vpelib/src/core/inc/color_bg.h`
- `src/amd/vpelib/src/core/inc/color_cs.h`
- `src/amd/vpelib/src/core/inc/color_gamma.h`
- `src/amd/vpelib/src/core/inc/color_gamut.h`
- `src/amd/vpelib/src/core/inc/color_table.h`
- `src/amd/vpelib/src/core/inc/color_test_values.h`
- `src/amd/vpelib/src/core/inc/common.h`
- `src/amd/vpelib/src/core/inc/config_cache.h`
- `src/amd/vpelib/src/core/inc/config_writer.h`
- `src/amd/vpelib/src/core/inc/dpp.h`
- `src/amd/vpelib/src/core/inc/geometric_scaling.h`
- `src/amd/vpelib/src/core/inc/hw_shared.h`
- `src/amd/vpelib/src/core/inc/mpc.h`
- `src/amd/vpelib/src/core/inc/multi_pipe_segmentation.h`
- `src/amd/vpelib/src/core/inc/opp.h`
- `src/amd/vpelib/src/core/inc/plane_desc_writer.h`
- `src/amd/vpelib/src/core/inc/reg_helper.h`
- `src/amd/vpelib/src/core/inc/resource.h`
- `src/amd/vpelib/src/core/inc/shaper_builder.h`
- `src/amd/vpelib/src/core/inc/transform.h`
- `src/amd/vpelib/src/core/inc/vpe_assert.h`
- `src/amd/vpelib/src/core/inc/vpe_command.h`
- `src/amd/vpelib/src/core/inc/vpe_desc_writer.h`
- `src/amd/vpelib/src/core/inc/vpe_priv.h`
- `src/amd/vpelib/src/core/inc/vpe_spl_translation.h`
- `src/amd/vpelib/src/core/inc/vpe_visual_confirm.h`
- `src/amd/vpelib/src/core/inc/vpec.h`
- `src/amd/vpelib/src/core/mpc.c`
- `src/amd/vpelib/src/core/multi_pipe_segmentation.c`
- `src/amd/vpelib/src/core/resource.c`
- `src/amd/vpelib/src/core/shaper_builder.c`
- `src/amd/vpelib/src/core/vpe_scl_filters.c`
- `src/amd/vpelib/src/core/vpe_spl_translation.c`
- `src/amd/vpelib/src/core/vpe_visual_confirm.c`
- `src/amd/vpelib/src/core/vpelib.c`
- `src/amd/vpelib/src/imported/SPL/Makefile`
- `src/amd/vpelib/src/imported/SPL/dc_spl.c`
- `src/amd/vpelib/src/imported/SPL/dc_spl.h`
- `src/amd/vpelib/src/imported/SPL/dc_spl_filters.c`
- `src/amd/vpelib/src/imported/SPL/dc_spl_filters.h`
- `src/amd/vpelib/src/imported/SPL/dc_spl_isharp_filters.c`
- `src/amd/vpelib/src/imported/SPL/dc_spl_isharp_filters.h`
- `src/amd/vpelib/src/imported/SPL/dc_spl_scl_easf_filters.c`
- `src/amd/vpelib/src/imported/SPL/dc_spl_scl_easf_filters.h`
- `src/amd/vpelib/src/imported/SPL/dc_spl_scl_filters.c`
- `src/amd/vpelib/src/imported/SPL/dc_spl_scl_filters.h`
- `src/amd/vpelib/src/imported/SPL/dc_spl_types.h`
- `src/amd/vpelib/src/imported/SPL/spl_custom_float.c`
- `src/amd/vpelib/src/imported/SPL/spl_custom_float.h`
- `src/amd/vpelib/src/imported/SPL/spl_debug.h`
- `src/amd/vpelib/src/imported/SPL/spl_fixpt31_32.c`
- `src/amd/vpelib/src/imported/SPL/spl_fixpt31_32.h`
- `src/amd/vpelib/src/imported/SPL/spl_os_types.h`
- `src/amd/vpelib/src/utils/conversion.c`
- `src/amd/vpelib/src/utils/custom_float.c`
- `src/amd/vpelib/src/utils/custom_fp16.c`
- `src/amd/vpelib/src/utils/fixpt31_32.c`
- `src/amd/vpelib/src/utils/inc/calc_u64.h`
- `src/amd/vpelib/src/utils/inc/conversion.h`
- `src/amd/vpelib/src/utils/inc/custom_float.h`
- `src/amd/vpelib/src/utils/inc/custom_fp16.h`
- `src/amd/vpelib/src/utils/inc/fixed31_32.h`
- `src/amd/vpelib/src/utils/inc/vector.h`
- `src/amd/vpelib/src/utils/vector.c`
