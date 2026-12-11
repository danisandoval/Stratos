// The settings menu's text in Sega Rally's own Options font (D0006), read from the player's disc at run time as the
// game reads it; nothing from the disc is built in or written out. OPTION.DAT holds the font the Options screen writes
// its sound names with (0x0603436c): the digits, the capitals and '.', each 8 x 16 dots of 256 colours, unpacked by the
// game into VDP2 VRAM 0x25E0E000 (character 0x700; glyph g's top cell is 0x700 + 2g, its bottom one 0x74A + 2g). Its row
// names' word cells (VRAM 0x25E03000) give the colon (cells 0x1B6 and 0x1C8). The colours are the Options screen's own
// palettes: 0x20 white (a row's name), 0x30 grey (a value not chosen), 0x40 yellow (the chosen value, the selected
// row's name), 0x70 orange (the chosen value on the selected row).
//
// Unpacked on the host (the format of the game's 0x06015870), never through game code: game memory is not touched.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "cd/iso9660.h"

namespace stratos::app {

// An RGBA picture (straight alpha), rows top to bottom: what the settings menu draws into.
struct Canvas {
    int width = 0, height = 0;
    std::vector<std::uint8_t> rgba;
    void reset(int w, int h);
    // A rectangle of one colour, blended over what is there by its alpha (0..255).
    void fill(int x, int y, int w, int h, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a);
};

enum class Ink : std::uint8_t { White, Grey, Yellow, Orange };

class SettingsFont {
public:
    static constexpr int kAdvance = 8, kHeight = 16;
    // Reads OPTION.DAT from the disc and unpacks the font; false and `error` set when the file is not as expected.
    bool load(const cd::Iso9660& iso, std::string& error);
    bool loaded() const { return loaded_; }
    // Whether the font draws `c` (lower case is drawn as capitals).
    static bool has(char c);
    // Draws `text` with its top-left at (x, y) (each character 8 x 16; the letters' dots are rows 3 to 12), at
    // `alpha` (0..255) over the canvas. Characters the font lacks are drawn as spaces. Returns the width drawn.
    int draw(Canvas& canvas, int x, int y, std::string_view text, Ink ink, std::uint8_t alpha = 255) const;
    // The glyph index of `c` (0-9 digits, 10-35 A-Z, 36 '.', 37 ':'), -1 for a space or a character the font lacks.
    static int glyph(char c);

private:
    static constexpr int kGlyphs = 38;
    std::array<std::array<std::uint8_t, 8 * 16>, kGlyphs> glyphs_{};  // colour indices, 0 = transparent
    std::array<std::array<std::uint32_t, 64>, 4> palettes_{};         // RGBA (A = 255), by Ink
    bool loaded_ = false;
};

// The byte-pair stream format of the game's 0x06015870 (a longword input count, then blocks of a pair table, a 16-bit
// packed count and the packed bytes), unpacked from `in` at `offset` into bytes. False when it runs past the input.
bool unpack_pairs(const std::vector<std::uint8_t>& in, std::size_t offset, std::vector<std::uint8_t>& out);

}  // namespace stratos::app
