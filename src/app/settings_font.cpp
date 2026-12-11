#include "app/settings_font.h"

#include <algorithm>

namespace stratos::app {

namespace {

// OPTION.DAT is a packed file (the game's 0x0600f354): a first sector of parts (destination, size, type, add), then
// each part from a sector boundary. Its first part is read as it is to work RAM 0x060E4000; the Options screen's list
// at 0x06033908 unpacks from it (sources biased by 0x038A3800 into that part).
constexpr std::uint32_t kPartBase = 0x060e4000;
constexpr std::size_t kPartOffset = 2048;
constexpr std::uint32_t kFontSource = 0x060e8e30;   // -> VDP2 VRAM 0x25E0E000 (character 0x700)
constexpr std::uint32_t kWordsSource = 0x060e4000;  // -> VDP2 VRAM 0x25E03000 (character 0x180)
constexpr int kWordsFirst = 0x180;
constexpr int kColonTop = 0x1b6, kColonBottom = 0x1c8;  // the colon of the row names ("HANDLING :")
// The palettes: 0x060E8950 -> colours 0x200 (palette 0x20), 0x060E8990 -> 0x300, 0x060E89D0 -> 0x400 (the colour list
// at 0x06033908's end), and 0x060E8A30 (0x02845230 + the bias) -> the selected row's colours (palette 0x70).
constexpr std::uint32_t kPalettes[4] = {0x060e8950, 0x060e8990, 0x060e89d0, 0x060e8a30};

std::uint32_t be32(const std::vector<std::uint8_t>& d, std::size_t at) {
    return std::uint32_t(d[at]) << 24 | std::uint32_t(d[at + 1]) << 16 | std::uint32_t(d[at + 2]) << 8 | d[at + 3];
}

std::size_t part_offset(std::uint32_t address) { return kPartOffset + (address - kPartBase); }

// A Saturn colour (RGB 5:5:5, red low) as RGBA.
std::uint32_t rgba_of(std::uint16_t c) {
    const auto x = [](unsigned v) { return (v << 3) | (v >> 2); };
    return x(c & 31) | x((c >> 5) & 31) << 8 | x((c >> 10) & 31) << 16 | 0xff000000u;
}

}  // namespace

void Canvas::reset(int w, int h) {
    width = w, height = h;
    rgba.assign(std::size_t(w) * std::size_t(h) * 4, 0);
}

void Canvas::fill(int x, int y, int w, int h, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
    const int x0 = std::max(0, x), y0 = std::max(0, y), x1 = std::min(width, x + w), y1 = std::min(height, y + h);
    for (int yy = y0; yy < y1; ++yy)
        for (int xx = x0; xx < x1; ++xx) {
            std::uint8_t* p = &rgba[(std::size_t(yy) * std::size_t(width) + std::size_t(xx)) * 4];
            // "over" with straight alpha
            const unsigned sa = a, da = p[3];
            const unsigned oa = sa + da * (255 - sa) / 255;
            if (oa == 0) continue;
            const auto mix = [&](unsigned s, unsigned d) { return std::uint8_t((s * sa + d * da * (255 - sa) / 255) / oa); };
            p[0] = mix(r, p[0]), p[1] = mix(g, p[1]), p[2] = mix(b, p[2]), p[3] = std::uint8_t(oa);
        }
}

bool unpack_pairs(const std::vector<std::uint8_t>& in, std::size_t offset, std::vector<std::uint8_t>& out) {
    out.clear();
    std::size_t s = offset;
    const auto get = [&](std::uint8_t& v) {
        if (s >= in.size()) return false;
        v = in[s++];
        return true;
    };
    if (s + 4 > in.size()) return false;
    std::int64_t count = std::int64_t(be32(in, s)) + 1;
    s += 4;
    std::uint8_t left[256], right[256] = {}, stack[512];
    for (;;) {
        std::uint8_t b = 0;
        if (!get(b)) return false;
        std::uint32_t run = b;
        if (--count == 0) break;
        for (int k = 0; k < 256; ++k) left[k] = std::uint8_t(k);
        std::uint32_t code = 0;
        for (;;) {
            if (run > 127) code += run - 127, run = 0;
            if (code == 0x100) break;
            for (std::uint32_t k = 0; k <= run && code < 0x100; ++k, ++code) {
                if (!get(b)) return false;
                --count;
                left[code] = b;
                if (b != code) {
                    if (!get(right[code])) return false;
                    --count;
                }
            }
            if (code >= 0x100) break;
            if (!get(b)) return false;
            run = b;
            --count;
        }
        std::uint8_t hi = 0, lo = 0;
        if (!get(hi) || !get(lo)) return false;
        std::uint32_t packed = std::uint32_t(hi) << 8 | lo;
        count -= 2;
        std::size_t sp = 0;
        for (;;) {
            std::uint8_t v = 0;
            if (sp != 0) {
                v = stack[--sp];
            } else {
                if (packed == 0) break;
                --packed;
                if (!get(v)) return false;
                --count;
            }
            if (left[v] == v) {
                out.push_back(v);
            } else {
                if (sp + 2 > sizeof stack) return false;
                stack[sp++] = right[v];
                stack[sp++] = left[v];
            }
        }
    }
    return true;
}

bool SettingsFont::load(const cd::Iso9660& iso, std::string& error) {
    const cd::FileEntry* f = iso.find("OPTION.DAT");
    if (!f) return error = "settings menu: no OPTION.DAT on the disc", false;
    std::vector<std::uint8_t> file;
    if (!iso.read(*f, file, error)) return false;
    // The first part: to 0x060E4000, read as it is (type 0).
    if (file.size() < kPartOffset || be32(file, 0) != kPartBase || file[8] != 0 || file[9] != 0)
        return error = "settings menu: OPTION.DAT is not the Options screen's packed file", false;
    std::vector<std::uint8_t> font, words;
    if (!unpack_pairs(file, part_offset(kFontSource), font) || font.size() < 74 * 64 ||
        !unpack_pairs(file, part_offset(kWordsSource), words) ||
        words.size() < std::size_t(kColonBottom - kWordsFirst) * 32 + 64)
        return error = "settings menu: OPTION.DAT's font does not unpack", false;
    // A glyph: its top cell then its bottom one, 8 x 8 bytes each.
    const auto put = [&](int g, const std::uint8_t* top, const std::uint8_t* bottom) {
        std::copy(top, top + 64, glyphs_[std::size_t(g)].begin());
        std::copy(bottom, bottom + 64, glyphs_[std::size_t(g)].begin() + 64);
    };
    for (int g = 0; g < 37; ++g) put(g, &font[std::size_t(2 * g) * 32], &font[std::size_t(0x4a + 2 * g) * 32]);
    put(37, &words[std::size_t(kColonTop - kWordsFirst) * 32], &words[std::size_t(kColonBottom - kWordsFirst) * 32]);
    for (int p = 0; p < 4; ++p) {
        const std::size_t at = part_offset(kPalettes[p]);
        if (at + 128 > file.size()) return error = "settings menu: OPTION.DAT's colours are missing", false;
        for (int c = 0; c < 64; ++c) {
            const std::size_t o = at + std::size_t(c) * 2;
            palettes_[std::size_t(p)][std::size_t(c)] =
                o + 1 < file.size() ? rgba_of(std::uint16_t(file[o] << 8 | file[o + 1])) : 0xff000000u;
        }
    }
    loaded_ = true;
    return true;
}

int SettingsFont::glyph(char c) {
    if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'Z') return 10 + (c - 'A');
    if (c == '.') return 36;
    if (c == ':') return 37;
    return -1;
}

bool SettingsFont::has(char c) { return c == ' ' || glyph(c) >= 0; }

int SettingsFont::draw(Canvas& canvas, int x, int y, std::string_view text, Ink ink, std::uint8_t alpha) const {
    const auto& pal = palettes_[std::size_t(ink)];
    int at = x;
    for (const char c : text) {
        const int g = glyph(c);
        if (g >= 0 && loaded_) {
            const auto& cells = glyphs_[std::size_t(g)];
            for (int row = 0; row < 16; ++row)
                for (int col = 0; col < 8; ++col) {
                    const std::uint8_t v = cells[std::size_t(row) * 8 + std::size_t(col)];
                    if (v == 0) continue;
                    const std::uint32_t rgba = pal[v & 63];
                    canvas.fill(at + col, y + row, 1, 1, std::uint8_t(rgba), std::uint8_t(rgba >> 8),
                                std::uint8_t(rgba >> 16), alpha);
                }
        }
        at += kAdvance;
    }
    return at - x;
}

}  // namespace stratos::app
