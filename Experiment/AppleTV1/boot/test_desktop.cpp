// SPDX-License-Identifier: GPL-3.0-only
#include "desktop.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

static atv_boot_info boot(unsigned w, unsigned h) {
    atv_boot_info info{};
    info.video = {0x10000000, 2, (w + 32) * 4, w, h, 32};
    return info;
}

static void frame(const deluxe::State& state, unsigned w, unsigned h,
                  const char* path, bool emulator, const deluxe::InputStatus* usb = nullptr) {
    auto info = boot(w, h);
    const size_t pitch = w + 32, n = pitch * h;
    constexpr uint32_t guard = 0xA5A5A5A5;
    std::vector<uint32_t> p(n + 2, guard);
    assert(deluxe::render(state, info, p.data() + 1, n * 4, emulator, usb));
    assert(p.front() == guard && p.back() == guard);
    unsigned changed = 0;
    for (unsigned y = 0; y < h; ++y) {
        for (unsigned x = 0; x < w; ++x)
            assert(p[1 + y * pitch + x] != guard);
        for (unsigned x = w; x < pitch; ++x)
            assert(p[1 + y * pitch + x] == guard);
        for (unsigned x = 0; x < w; ++x)
            changed += p[1 + y * pitch + x] == 0x0027634C;
    }
    assert(changed > w * h / 20);  // desktop chrome was drawn
    // Model zero-initialized QEMU video memory, preserving row padding.
    if (path) {
        for (unsigned y = 0; y < h; ++y)
            for (unsigned x = w; x < pitch; ++x)
                p[1 + y * pitch + x] = 0;
        FILE* f = std::fopen(path, "wb");
        assert(f);
        assert(std::fwrite(p.data() + 1, 4, n, f) == n);
        assert(std::fclose(f) == 0);
    }
}

int main(int argc, char** argv) {
    using namespace deluxe;
    State state;
    init(state);
    assert(state.selected == 0 && state.grid.population == 17 && state.grid.generation == 0);
    frame(state, 640, 480, nullptr, false);
    frame(state, 1280, 720, nullptr, false);
    frame(state, 1920, 1080, nullptr, true);

    // Small/invalid modes, stride, capacity and alignment cannot touch memory.
    uint32_t sentinel = 0x12345678;
    for (auto info : {boot(320, 200), boot(639, 480), boot(640, 359), boot(640, 480)}) {
        assert(!render(state, info, &sentinel, sizeof sentinel, false));
        assert(sentinel == 0x12345678);
    }
    auto invalid = boot(640, 480);
    invalid.video.pitch = 16;
    assert(!render(state, invalid, &sentinel, 10000000, false));
    invalid = boot(640, 480);
    invalid.video.base = 0x100000;
    assert(!render(state, invalid, &sentinel, 10000000, false));
    assert(!render(state, boot(640, 480), nullptr, 10000000, false));
    assert(!render(state, boot(640, 480),
        reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(&sentinel) + 1),
        10000000, false));
    assert(sentinel == 0x12345678);

    // Exercise the original six-entry Burrows roster and real Life engine.
    key(state, Key::right);
    assert(state.selected == 1);
    key(state, Key::enter);
    assert(state.pending && state.page == Page::desktop);
    key(state, Key::down);
    assert(state.selected == 3 && !state.pending);
    key(state, Key::enter);
    assert(state.page == Page::resources);
    frame(state, 640, 480, nullptr, true);
    key(state, Key::escape);
    key(state, Key::up);
    key(state, Key::left);
    assert(state.selected == 0);
    key(state, Key::enter);
    assert(state.page == Page::tessera);
    assert(tg_get(&state.grid, 12, 43) && !tg_get(&state.grid, 13, 42));
    key(state, Key::step);
    assert(state.grid.generation == 1 && state.grid.population == 17);
    assert(!tg_get(&state.grid, 12, 43) && tg_get(&state.grid, 13, 42));
    frame(state, 1280, 720, nullptr, true);
    key(state, Key::reset);
    assert(state.grid.generation == 0 && tg_get(&state.grid, 12, 43));
    key(state, Key::escape);
    assert(state.page == Page::desktop);

    // QEMU readback reference frames, generated using the same renderer on
    // ordinary host RAM. Always also execute the assertions above.
    if (argc == 5) {
        unsigned w = std::strcmp(argv[1], "720") == 0 ? 1280 : 640;
        unsigned h = w == 1280 ? 720 : 480;
        bool emulator = std::strcmp(argv[2], "qemu") == 0;
        deluxe::InputStatus status{1,1,1,0,true};
        const deluxe::InputStatus* usb = nullptr;
        if (std::strcmp(argv[2], "usb") == 0) usb = &status;
        else if (std::strcmp(argv[2], "usb-keyboard") == 0) { status.mice = 0; usb = &status; }
        else if (std::strcmp(argv[2], "usb-empty") == 0) { status.mice = status.keyboards = 0; usb = &status; }
        else if (std::strcmp(argv[2], "usb-mouse") == 0) { status.keyboards = 0; usb = &status; }
        else if (std::strcmp(argv[2], "usb-hub") == 0) { status.hubs=1; usb=&status; }
        else if (std::strcmp(argv[2], "usb-hub-keyboard") == 0) { status.hubs=1; status.mice=0; usb=&status; }
        else if (std::strcmp(argv[2], "usb-hub-mouse") == 0) { status.hubs=1; status.keyboards=0; usb=&status; }
        else if (std::strcmp(argv[2], "usb-hub-empty") == 0) { status.hubs=1; status.keyboards=status.mice=0; usb=&status; }
        else if (std::strcmp(argv[2], "usb-gate") == 0) { status = {}; usb = &status; }
        else if (std::strcmp(argv[2], "usb-none") == 0) { status = {}; status.dma_safe = true; usb = &status; }
        init(state);
        if (std::strcmp(argv[3], "tessera") == 0) key(state, Key::enter);
        else if (std::strcmp(argv[3], "step") == 0) {
            key(state, Key::enter); key(state, Key::step);
        } else if (std::strcmp(argv[3], "resources") == 0) {
            key(state, Key::right); key(state, Key::down); key(state, Key::enter);
        } else if (std::strcmp(argv[3], "selected3") == 0) {
            key(state, Key::right); key(state, Key::down);
        } else if (std::strcmp(argv[3], "selected1") == 0) key(state, Key::right);
        else assert(std::strcmp(argv[3], "desktop") == 0);
        frame(state, w, h, argv[4], emulator, usb);
    } else assert(argc == 1);
    std::puts("PASS: desktop, framebuffer guards/pitch, app navigation, resources, Life step/reset");
}
