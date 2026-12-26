// SPDX-License-Identifier: GPL-3.0-only
#include "desktop.hpp"
#ifdef VEGA_USB_INPUT
#include "uhci.hpp"
#endif

#ifdef VEGA_QEMU_KEYS
// Emulator only: a PC's i8042, not the Apple TV's USB controller.
static uint8_t read_port(uint16_t port) {
    uint8_t value;
    asm volatile("inb %1,%0" : "=a"(value) : "Nd"(port));
    return value;
}

static bool poll_key(deluxe::Key& key, bool& extended) {
    uint8_t status = read_port(0x64);
    if (!(status & 1u)) return false;
    uint8_t code = read_port(0x60);
    if (status & 0xE0u) { extended = false; return false; }
    if (code == 0xE0u) { extended = true; return false; }
    bool was_extended = extended;
    extended = false;
    if (code & 0x80u) return false;
    using deluxe::Key;
    if (was_extended) {
        switch (code) {
        case 0x48: key = Key::up; return true;
        case 0x50: key = Key::down; return true;
        case 0x4B: key = Key::left; return true;
        case 0x4D: key = Key::right; return true;
        default: return false;
        }
    }
    switch (code) {
    case 0x1C: key = Key::enter; return true;
    case 0x01: key = Key::escape; return true;
    case 0x39: key = Key::step; return true;
    case 0x13: key = Key::reset; return true;
    default: return false;
    }
}
#endif

extern "C" void probe_main(uint32_t address) {
    atv_boot_info info;
    uint32_t span;
    if ((address & 3u) || !atv_ram_range(address, ATV_BOOTARGS_MIN) ||
        !atv_decode_bootargs(reinterpret_cast<const uint8_t*>(address),
                             ATV_BOOTARGS_MIN, &info) ||
        !atv_video_span(&info.video, &span))
        return;
    auto pixels = reinterpret_cast<volatile uint32_t*>(info.video.base);
    deluxe::State state;
    deluxe::init(state);
#ifdef VEGA_QEMU_KEYS
    if (!deluxe::render(state, info, pixels, span, true)) return;
    bool extended = false;
    for (;;) {
        deluxe::Key key;
        if (poll_key(key, extended) && deluxe::key(state, key))
            deluxe::render(state, info, pixels, span, true);
        asm volatile("pause");
    }
#elif defined(VEGA_USB_INPUT)
    deluxe::usb::Status status;
    if (!deluxe::render(state, info, pixels, span, false)) return;
    bool ready = deluxe::usb::start(info, address, status);
    deluxe::render(state, info, pixels, span, false, &status);
    if (!ready) return;
    for (;;) {
        deluxe::Key key;
        auto before = status;
        bool redraw = deluxe::usb::poll(key, status) && deluxe::key(state, key);
        if (redraw || before.controllers != status.controllers ||
            before.keyboards != status.keyboards || before.mice != status.mice ||
            before.receivers != status.receivers || before.hubs != status.hubs)
            deluxe::render(state, info, pixels, span, false, &status);
        if (!status.controllers) return;
        asm volatile("pause");
    }
#else
    deluxe::render(state, info, pixels, span, false);
    // The assembly entry halts. No physical keyboard, disk or network I/O.
#endif
}
