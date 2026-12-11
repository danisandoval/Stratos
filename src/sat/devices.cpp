#include "sat/devices.h"

#include "sat/machine.h"
#include "sat/scu.h"

namespace stratos::sat {

namespace {

// SMPC: a command written to COMREG completes at once (decision 0001: devices finish immediately). The busy flag
// SF clears, OREG31 echoes the command and SR says no more data; nothing else is modelled here (the peripheral
// library is native, src/game/lib_per.cpp; the slave SH-2 switches have no effect). SNDON / SNDOFF start and stop
// the native sound driver.
class SmpcDevice final : public Device {
public:
    SmpcDevice() : Device("SMPC", 0x80) {}
    void write(std::uint32_t offset, int size, std::uint32_t value) override {
        Device::write(offset, size, value);
        if (offset + std::uint32_t(size) - 1 == kComreg) {
            const std::uint8_t command = std::uint8_t(value);
            set_reg(kOreg31, 1, command);
            set_reg(kSr, 1, 0x40);
            set_reg(kSf, 1, 0);
            if (command == kSndOn) machine().sound.start();
            if (command == kSndOff) machine().sound.stop();
            ++commands;
        }
    }
    std::uint64_t commands = 0;

private:
    static constexpr std::uint32_t kComreg = 0x1f, kOreg31 = 0x5f, kSr = 0x61, kSf = 0x63;
    static constexpr std::uint8_t kSndOn = 0x06, kSndOff = 0x07;
};

}  // namespace

void Vdp1Device::write(std::uint32_t offset, int size, std::uint32_t value) {
    Device::write(offset, size, value);
    const std::uint32_t last = offset + std::uint32_t(size) - 1;
    if (offset <= kFbcr + 1 && last >= kFbcr && (reg(kFbcr, 2) & 3) == 3) change_requested_ = true;
    if (offset <= kPtmr + 1 && last >= kPtmr && (reg(kPtmr, 2) & 3) == 1) draw();
}

void Vdp1Device::vblank() {
    // FBCR's FCM bit clear: automatic frame change at every field (the menus run so; 0x06005502).
    const bool automatic = (reg(kFbcr, 2) & 2) == 0;
    if (!change_requested_ && !automatic) return;
    change_requested_ = false;
    ++changes;
    std::swap(shown_, drawn_);
    if ((reg(kPtmr, 2) & 3) == 2) draw();
}

void Vdp1Device::draw() {
    drawn_.vram = mem_.vdp1_vram;
    drawn_.erase_word = std::uint16_t(reg(kEwdr, 2));
}

void map_default_devices(Memory& mem) {
    // Register files of the hardware the game touches (docs/decisions/0001). Behaviour is added where the game
    // needs it; until then a register reads back what was written.
    mem.map_device(0x00100000, std::make_unique<SmpcDevice>());
    mem.map_device(0x01000000, std::make_unique<Device>("MINIT", 4));
    mem.map_device(0x01800000, std::make_unique<Device>("SINIT", 4));
    mem.map_device(0x05890000, std::make_unique<Device>("CD block", 0x40));
    mem.map_device(0x05898000, std::make_unique<Device>("CD data", 4));
    mem.map_device(0x05B00000, std::make_unique<Device>("SCSP", 0x1000));
    mem.map_device(0x05D00000, std::make_unique<Vdp1Device>(mem));
    mem.map_device(0x05F80000, std::make_unique<Device>("VDP2 regs", 0x120));
    mem.map_device(0x05FE0000, std::make_unique<ScuDevice>(mem));
    mem.map_device(0xFFFFFE00, std::make_unique<Device>("SH-2 on-chip", 0x200));
}

}  // namespace stratos::sat
