# Native video: VDP1 drawing and VDP2 composition on the GPU with Direct3D 12 through src/rhi (D0004 item 5). The HLSL is
# baked at build time by DXC (cmake/Dxc.cmake); no shader is compiled at run time.
add_library(stratos_gfx STATIC renderer.cpp renderer_d3d12.cpp rotation.cpp vdp1_list.cpp)
stratos_target(stratos_gfx)
target_link_libraries(stratos_gfx PRIVATE stratos_rhi)

include(Dxc)
stratos_shaders(stratos_gfx)
# Every shader at Shader Model 6.5 (owner, 2026-12-03): no SM 6.6 feature; the descriptor heap through the heap tables
# (src/rhi/shaders/rhi_heap.hlsli).
set(STRATOS_SM 6_5)
set(RHI_HEAP ${CMAKE_SOURCE_DIR}/src/rhi/shaders/rhi_heap.hlsli)
set(RHI_SAMPLERS ${CMAKE_SOURCE_DIR}/src/rhi/shaders/rhi_samplers.hlsli)
foreach(shader vdp1 vdp2)
  foreach(stage vs ps)
    stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/${shader}.hlsl ${stage}_main ${stage}_${STRATOS_SM}
      g_${shader}_${stage} DEPENDS ${RHI_HEAP})
  endforeach()
endforeach()
# The scaled drawing (D0005): the same sources with a define; the entries above are unchanged.
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1.hlsl vs_main vs_${STRATOS_SM} g_vdp1x_vs DXC_ARGS -D VDP1_SCALED=1)
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1.hlsl ps_main ps_${STRATOS_SM} g_vdp1x_ps DXC_ARGS -D VDP1_SCALED=1)
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp2.hlsl ps_main ps_${STRATOS_SM} g_vdp2x_ps DXC_ARGS -D VDP2_SCALED=1
  DEPENDS ${RHI_HEAP})
# The widescreen composition (D0005, enhanced mode only).
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp2.hlsl ps_main ps_${STRATOS_SM} g_vdp2w_ps DXC_ARGS -D VDP2_SCALED=1
  -D VDP2_WIDE=1 DEPENDS ${RHI_HEAP})
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/blit.hlsl ps_blit ps_${STRATOS_SM} g_blit_linear_ps DXC_ARGS
  -D BLIT_LINEAR=1 DEPENDS ${RHI_SAMPLERS} ${RHI_HEAP})
# The modern renderer's 3D pass (D0005 decision 8, enhanced mode only).
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1m.hlsl vs_main vs_${STRATOS_SM} g_vdp1m_vs)
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1m.hlsl ps_main ps_${STRATOS_SM} g_vdp1m_ps)
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1m.hlsl vs_clear vs_${STRATOS_SM} g_vdp1m_clear_vs)
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1m.hlsl ps_clear ps_${STRATOS_SM} g_vdp1m_clear_ps)
# Without rasterizer-ordered views: the 2D commands (any device), and the depth fallback (per-pixel lists, resolved).
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1m.hlsl ps_main ps_${STRATOS_SM} g_vdp1m_flat_ps DXC_ARGS
  -D VDP1M_NO_ROV=1)
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1m.hlsl ps_main ps_${STRATOS_SM} g_vdp1m_lists_ps DXC_ARGS
  -D VDP1M_LISTS=1)
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1m.hlsl ps_clear ps_${STRATOS_SM} g_vdp1m_lists_clear_ps
  DXC_ARGS -D VDP1M_LISTS=1)
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1m.hlsl ps_resolve ps_${STRATOS_SM} g_vdp1m_resolve_ps
  DXC_ARGS -D VDP1M_LISTS=1)
# Bilinear texture filtering (D0005, `[video] texture_filter = bilinear`): the same sources with the colour target and
# the VDP2 colour layer (vdp1m.hlsl VDP1M_BILINEAR, vdp1.hlsl VDP1_COLOR, vdp2.hlsl VDP2_SPRITE_COLOR). The nearest
# entries above are unchanged; the clear and the vertex shaders are shared.
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1.hlsl ps_main ps_${STRATOS_SM} g_vdp1xc_ps DXC_ARGS
  -D VDP1_SCALED=1 -D VDP1_COLOR=1)
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp2.hlsl ps_main ps_${STRATOS_SM} g_vdp2xc_ps DXC_ARGS
  -D VDP2_SCALED=1 -D VDP2_SPRITE_COLOR=1 DEPENDS ${RHI_HEAP})
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp2.hlsl ps_main ps_${STRATOS_SM} g_vdp2wc_ps DXC_ARGS
  -D VDP2_SCALED=1 -D VDP2_WIDE=1 -D VDP2_SPRITE_COLOR=1 DEPENDS ${RHI_HEAP})
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1m.hlsl ps_main ps_${STRATOS_SM} g_vdp1mc_ps DXC_ARGS
  -D VDP1M_BILINEAR=1)
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1m.hlsl ps_main ps_${STRATOS_SM} g_vdp1mc_flat_ps DXC_ARGS
  -D VDP1M_NO_ROV=1 -D VDP1M_BILINEAR=1)
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1m.hlsl ps_main ps_${STRATOS_SM} g_vdp1mc_lists_ps DXC_ARGS
  -D VDP1M_LISTS=1 -D VDP1M_BILINEAR=1)
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1m.hlsl ps_resolve ps_${STRATOS_SM} g_vdp1mc_resolve_ps
  DXC_ARGS -D VDP1M_LISTS=1 -D VDP1M_BILINEAR=1)
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1m_scan.hlsl vs_scan vs_${STRATOS_SM} g_vdp1m_scan_vs)
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1m_scan.hlsl ps_scan ps_${STRATOS_SM} g_vdp1m_scan_ps)
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/vdp1m_scan.hlsl ps_scan_reset ps_${STRATOS_SM} g_vdp1m_scan_reset_ps)
# The scaled picture to the window: one box resample from a whole multiple (D0005, as Kamata's 2D layer).
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/box.hlsl ps_box ps_${STRATOS_SM} g_box_ps DEPENDS ${RHI_HEAP})
# The CRT display (D0005, `[video] display = crt`): the last pass in place of the box resample.
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/crt.hlsl ps_crt ps_${STRATOS_SM} g_crt_ps
  DEPENDS ${RHI_SAMPLERS} ${RHI_HEAP})
# The settings menu's overlay (D0006): drawn only while the menu holds the game.
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/overlay.hlsl ps_overlay ps_${STRATOS_SM} g_overlay_ps
  DEPENDS ${RHI_SAMPLERS} ${RHI_HEAP})
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/blit.hlsl vs_blit vs_${STRATOS_SM} g_blit_vs
  DEPENDS ${RHI_SAMPLERS} ${RHI_HEAP})
stratos_bake_shader(stratos_gfx ${CMAKE_CURRENT_SOURCE_DIR}/blit.hlsl ps_blit ps_${STRATOS_SM} g_blit_ps
  DEPENDS ${RHI_SAMPLERS} ${RHI_HEAP})
