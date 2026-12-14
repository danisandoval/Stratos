// The enhanced widescreen (D0005): the wide VDP1 list built from the capture (src/game/wide.h) for the list the VDP1
// shows. Only the enhanced mode (a resolution other than original) and run --aspect use it.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "gfx/renderer.h"
#include "gfx/vdp1_list.h"

namespace stratos::app {

// The native dots added on each side of a display `w` dots wide shown at `aspect` (Hor+: the same vertical field of
// view, the width widened); 0 at 4:3 or narrower.
int wide_margin(int w, double aspect);

struct WideStats {
    std::uint64_t pictures = 0, widened = 0;  // pictures asked for, pictures widened
    std::uint64_t scene = 0, side = 0;        // 3D commands kept, side commands added
    std::uint64_t side_run = 0;               // of those, from the side run's blocks (src/game/wide.h seal())
    std::uint64_t replaced = 0;               // polygons the game cut at the 4:3 edges, redrawn whole
    std::uint64_t unmatched = 0;              // pictures with no captured frame matching the shown list
};

// The modern renderer's 3D models on a 2D screen (car select's turning cars: models drawn at a screen offset, which
// the capture records with their camera-space vertices): the shown list's polygons of such models, anchored at their
// commands (sorted by anchor), for Renderer::set_quad_models. Empty when the capture matches no frame of the list.
void menu_models(const std::uint8_t* vram, std::vector<gfx::Vdp1Poly3D>& out);

// Fills `out` (margin, scene commands, side commands, HUD layers) for the list in `vram` (VDP1 VRAM as shown) and the
// VDP2 registers `vdp2_regs`, a display `width` dots wide. False when the shown list is not a 3D scene the capture
// matches (menus, 2D screens): show it 4:3.
// With `modern` (D0005 decision 8): no side or replacing commands; the frame's 3D polygons go to out.polys instead,
// for the modern renderer's 3D pass (any margin, 0 included).
// `hud_cells`, when given, are wide_hud_cells of the same view and size, already made by the caller (not made again).
bool build_wide(const std::uint8_t* vram, const gfx::Vdp2View& vdp2, int width, int height, int margin, int hud,
                gfx::Vdp1Wide& out, WideStats* stats, bool modern = false,
                const std::vector<std::array<int, 4>>* hud_cells = nullptr);

// The screen boxes (native dots, x0 y0 x1 y1) of the non-empty characters of the VDP2 `layers` (bit n: NBGn) on a
// w x h display: the VDP2 HUD's pieces, clustered with the VDP1's 2D commands into elements (Vdp1Wide::hud_boxes).
void wide_hud_cells(const std::uint8_t* regs, const std::uint8_t* vram, std::uint32_t layers, int w, int h,
                    std::vector<std::array<int, 4>>& out);

// The VDP2 layers drawn over the 3D view (bit n: NBGn on, with a priority above every sprite priority): the HUD's.
std::uint32_t vdp2_hud_layers(const std::uint8_t* regs);

}  // namespace stratos::app
