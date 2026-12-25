// Native stand-in for the SDK's GFS file system and the CD block init it relies on (docs/porting.md rule 7).
// The game opens one file at a time by name, asks its size, starts a read and transfers it sector by sector
// (0x0600ef00, 0x0600f154, 0x0600f354). Here the file comes straight from the CHD; a read completes at once, and
// ends any CD audio (sat::Machine::CdDrive::data_read).
//
// Contract kept from the library: file ids are positions in the root directory record list (0 ".", 1 "..",
// then the files in disc order), handles are addresses inside the work area the game gave GFS_Init, and the
// file position moves by whole sectors. Not modelled: the directory records GFS writes into the game's
// directory table and the library's own state in its work area (a RAM compare masks that area).
#include <algorithm>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "game/functions.h"
#include "game/lib.h"
#include "sat/machine.h"
#include "sat/snapshot.h"

namespace stratos::game {

namespace {

constexpr std::uint32_t kSector = cd::kUserSectorBytes;
constexpr int kFirstFileId = 2;  // after "." and ".."

struct OpenFile {
    const cd::FileEntry* entry = nullptr;
    int fid = 0;
    std::uint32_t sector = 0;  // read position, in sectors from the start of the file
    int tmode = 0;
    int gmode = 0;
};

struct Gfs {
    cd::SectorSource* disc = nullptr;
    const cd::Iso9660* fs = nullptr;
    std::uint32_t work = 0;
    int open_max = 0;
    std::uint32_t error_func = 0;
    std::map<std::uint32_t, OpenFile> open;  // by handle address
};

Gfs& gfs() {
    static Gfs g;
    return g;
}

int entry_count() { return int(gfs().fs->files().size()) + kFirstFileId; }

OpenFile* handle(int h) {
    auto it = gfs().open.find(std::uint32_t(h));
    return it == gfs().open.end() ? nullptr : &it->second;
}

std::string saturn_string(Ptr<char> s, std::size_t max) {
    std::string out;
    for (std::size_t i = 0; i < max; ++i) {
        const char c = char(mem().r8(s.addr + std::uint32_t(i)));
        if (c == 0) break;
        out += c;
    }
    return out;
}

}  // namespace

void gfs_attach(cd::SectorSource& disc, const cd::Iso9660& fs) {
    gfs() = Gfs{};
    gfs().disc = &disc;
    gfs().fs = &fs;
}

void copy_to_saturn(std::uint32_t address, const std::uint8_t* data, std::uint32_t size) {
    if (size == 0) return;
    if (std::uint8_t* p = mem().host(address, size)) {
        std::memcpy(p, data, size);
        return;
    }
    for (std::uint32_t i = 0; i < size; ++i) mem().w8(address + i, data[i]);
}

// 0x06037094: GFS_Init(open_max, work, dirtbl): returns the number of entries in the root directory.
int f_06037094(int open_max, uint work, Ptr<int> dirtbl) {
    if (!gfs().fs) sat::fatal("GFS_Init before a disc was attached");
    gfs().work = work;
    gfs().open_max = open_max;
    gfs().open.clear();
    return entry_count();
}

// 0x0603717c: GFS_LoadDir(fid, dirtbl): loads a directory's records into the table; returns their count.
// The disc has only the root directory.
int f_0603717c(int fid, Ptr<int> dirtbl) { return entry_count(); }

// 0x06037218: GFS_SetDir(dirtbl): makes a loaded directory current (always the root here).
void f_06037218(Ptr<int> dirtbl) {}

// 0x06037274: GFS_NameToId(name): file id of a name in the current directory, or a negative error.
int f_06037274(Ptr<char> name) {
    const std::string wanted = saturn_string(name, 32);
    const auto& files = gfs().fs->files();
    for (std::size_t i = 0; i < files.size(); ++i)
        if (files[i].path == wanted) return int(i) + kFirstFileId;
    return -1;
}

// 0x060373ee: GFS_Open(fid): a handle (an address in the work area), or 0 when the id is not a file or every
// handle is in use.
int f_060373ee(int fid) {
    const auto& files = gfs().fs->files();
    if (fid < kFirstFileId || fid >= entry_count()) return 0;
    for (int slot = 0; slot < std::max(gfs().open_max, 1); ++slot) {
        const std::uint32_t h = gfs().work + 0x100 + std::uint32_t(slot) * 0x100;
        if (gfs().open.count(h)) continue;
        OpenFile f;
        f.entry = &files[std::size_t(fid - kFirstFileId)];
        f.fid = fid;
        gfs().open[h] = f;
        return int(h);
    }
    return 0;
}

// 0x06037488: GFS_Close(handle).
void f_06037488(int h) { gfs().open.erase(std::uint32_t(h)); }

// 0x060375d2: GFS_ByteToSct(handle, bytes): sectors that hold that many bytes.
int f_060375d2(int h, int bytes) {
    if (!handle(h)) return 0;
    return int((std::uint32_t(bytes) + kSector - 1) / kSector);
}

// 0x06037680: GFS_GetFileInfo(handle, &fid, &sector_size, &file_size, &attributes); null pointers are skipped.
void f_06037680(int h, Ptr<int> fid, Ptr<int> sector_size, Ptr<int> file_size, Ptr<uint> attributes) {
    const OpenFile* f = handle(h);
    if (!f) return;
    if (fid) *fid = f->fid;
    if (sector_size) *sector_size = int(kSector);
    if (file_size) *file_size = int(f->entry->size);
    if (attributes) *attributes = 0u;
}

// 0x060377b0: GFS_Fread(handle, sectors, buffer, buffer_size): transfers the next `sectors` sectors of the file,
// at most buffer_size bytes of them, and moves the position past them. Returns the bytes transferred.
int f_060377b0(int h, int sectors, Ptr<undefined1> buffer, int buffer_size) {
    OpenFile* f = handle(h);
    if (!f || sectors <= 0 || buffer_size <= 0) return 0;
    const std::uint32_t size = f->entry->size;
    const std::uint32_t start = f->sector * kSector;
    if (start >= size) return 0;
    const std::uint32_t bytes =
        std::min({std::uint32_t(sectors) * kSector, std::uint32_t(buffer_size), size - start});
    std::vector<std::uint8_t> data((bytes + kSector - 1) / kSector * kSector);
    for (std::uint32_t s = 0; s * kSector < bytes; ++s) {
        std::span<std::uint8_t, kSector> out(data.data() + s * kSector, kSector);
        if (!gfs().disc->read_user_sector(f->entry->lba + f->sector + s, out))
            sat::fatal("GFS: cannot read sector of " + f->entry->path);
    }
    copy_to_saturn(buffer.addr, data.data(), bytes);
    const std::uint32_t file_sectors = (size + kSector - 1) / kSector;
    f->sector = std::min(f->sector + std::uint32_t(sectors), file_sectors);
    // The one pickup: CD-DA still playing (the name entry's, which loops) ends at the next load, as on the Saturn.
    sat::machine().cd.data_read(f->entry->lba + 150 + f->sector);
    return int(bytes);
}

// 0x0603797e: GFS_NwCdRead(handle, sectors): starts reading into the CD buffer. Reads complete at once here.
void f_0603797e(int h, int sectors) {}

// 0x06037c74: GFS_SetTmode(handle, mode): sets the transfer mode (CPU, SCU or SH-2 DMA); returns the old one.
int f_06037c74(int h, int mode) {
    OpenFile* f = handle(h);
    if (!f) return 0;
    const int old = f->tmode;
    f->tmode = mode;
    return old;
}

// 0x06037d28: GFS_SetGmode(handle, mode): sets the CD buffer gathering mode; returns the old one.
int f_06037d28(int h, int mode) {
    OpenFile* f = handle(h);
    if (!f) return 0;
    const int old = f->gmode;
    f->gmode = mode;
    return old;
}

// 0x06037e74: GFS_SetErrFunc(function, object): the function GFS calls on an error. Native reads do not fail
// recoverably (a bad sector stops the run), so it is only kept.
void f_06037e74(Ptr<code> function, undefined4 object) { gfs().error_func = function.addr; }

// 0x06038c4c: CD block init (standby time, ECC and retry counts). Nothing to set up; returns success.
int f_06038c4c(byte iflag, undefined2 standby, undefined1 ecc, undefined1 retry) { return 0; }

void gfs_state_part() { sat::add_state_value("gfs", gfs()); }

}  // namespace stratos::game
