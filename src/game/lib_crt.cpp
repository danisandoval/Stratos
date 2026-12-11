// Native stand-ins for the C runtime routines linked into 0RALLY.DAT (docs/porting.md rule 7). The division
// helpers (0x06035a2c signed divide, 0x06035ae0 its sibling) take their operands in r1/r0; ported code writes
// them as C operators at the call site instead of calling them.
#include "game/functions.h"

namespace stratos::game {

// 0x06035ba8: memmove(dst, src, n), byte by byte; overlapping ranges are copied in the safe direction.
Ptr<undefined1> f_06035ba8(Ptr<undefined1> dst, Ptr<undefined1> src, uint n) {
    if (dst == src) return dst;
    if (dst < src) {
        for (uint i = 0; i < n; ++i) mem().w8(dst.addr + i, mem().r8(src.addr + i));
    } else {
        for (uint i = n; i-- > 0;) mem().w8(dst.addr + i, mem().r8(src.addr + i));
    }
    return dst;
}

// 0x06035c04: strncpy(dst, src, n): copies up to n characters and pads the rest of n with zeros.
Ptr<char> f_06035c04(Ptr<char> dst, Ptr<char> src, uint n) {
    uint i = 0;
    for (; i < n; ++i) {
        const std::uint8_t c = mem().r8(src.addr + i);
        if (c == 0) break;
        mem().w8(dst.addr + i, c);
    }
    for (; i < n; ++i) mem().w8(dst.addr + i, 0);
    return dst;
}

}  // namespace stratos::game
