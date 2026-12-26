// SPDX-License-Identifier: GPL-3.0-only
#include "desktop.hpp"

namespace deluxe {
namespace {
constexpr int W = 640, H = 360;
constexpr uint32_t outside = 0x0012211E, background = 0x00DDEBE1;
constexpr uint32_t ink = 0x00213934, muted = 0x00496358;
constexpr uint32_t green = 0x0027634C, paper = 0x00F7FCF7;
constexpr uint32_t line = 0x00A4C0AE, soft = 0x00C7E0CD;
constexpr uint32_t warning = 0x00865B23;

int low(int a, int b) { return a < b ? a : b; }
int high(int a, int b) { return a > b ? a : b; }

struct Surface {
    volatile uint32_t* pixels;
    int width, height, stride, vx, vy, vw, vh;

    void fill(int x, int y, int w, int h, uint32_t color) {
        // All callers use small virtual coordinates and nonnegative sizes.
        if (w <= 0 || h <= 0) return;
        int left = high(0, x), top = high(0, y);
        int right = low(W, x + w), bottom = low(H, y + h);
        if (left >= right || top >= bottom) return;
        left = vx + left * vw / W;
        right = vx + right * vw / W;
        top = vy + top * vh / H;
        bottom = vy + bottom * vh / H;
        for (int row = top; row < bottom; ++row)
            for (int col = left; col < right; ++col)
                pixels[row * stride + col] = color;
    }

    void text(int x, int y, const char* s, uint32_t color, int scale = 2) {
        for (; *s && x + 5 * scale <= W; ++s, x += 6 * scale) {
            for (unsigned row = 0; row < 7; ++row) {
                unsigned bits = atv_glyph(*s, row);
                for (unsigned col = 0; col < 5; ++col)
                    if (bits & (16u >> col))
                        fill(x + int(col) * scale, y + int(row) * scale,
                             scale, scale, color);
            }
        }
    }

    void number(int x, int y, uint32_t number, uint32_t color) {
        char digits[11];
        unsigned n = 10;
        digits[n] = 0;
        do {
            digits[--n] = char('0' + number % 10);
            number /= 10;
        } while (number);
        text(x, y, digits + n, color);
    }
};

void seed(tg_grid& grid) {
    tg_clear(&grid);
    tg_rule(&grid, 0);
    grid.wrap = 1;
    // Two gliders, a blinker and a stable block.
    for (unsigned n = 0; n < 2; ++n) {
        unsigned x = 9 + n * 22, y = 9 + n * 19;
        tg_set(&grid, x + 1, y, 1);
        tg_set(&grid, x + 2, y + 1, 1);
        tg_set(&grid, x, y + 2, 1);
        tg_set(&grid, x + 1, y + 2, 1);
        tg_set(&grid, x + 2, y + 2, 1);
    }
    for (unsigned x = 12; x < 15; ++x) tg_set(&grid, x, 43, 1);
    for (unsigned y = 48; y < 50; ++y)
        for (unsigned x = 46; x < 48; ++x) tg_set(&grid, x, y, 1);
}

void grid(Surface& s, const tg_grid& g, int x, int y, int cell) {
    s.fill(x - 2, y - 2, TG_N * cell + 4, TG_N * cell + 4, line);
    s.fill(x, y, TG_N * cell, TG_N * cell, outside);
    for (unsigned row = 0; row < TG_N; ++row)
        for (unsigned col = 0; col < TG_N; ++col)
            if (tg_get(&g, col, row))
                s.fill(x + int(col) * cell, y + int(row) * cell,
                       cell, cell, 0x0089E3A2);
}

void desktop(Surface& s, const State& state) {
    s.text(16, 65, "APPLICATIONS", muted);
    for (unsigned i = 0; i < unsigned(vega::burrows_count); ++i) {
        int x = 16 + int(i % 2) * 168, y = 89 + int(i / 2) * 67;
        bool selected = i == state.selected;
        bool ready = i == 0 || i == 3;
        s.fill(x, y, 160, 59, selected ? green : line);
        s.fill(x + 2, y + 2, 156, 55, selected ? soft : paper);
        s.text(x + 8, y + 10, vega::burrows_apps[i].title, ink);
        s.text(x + 8, y + 32, ready ? "AVAILABLE" : "PORT PENDING",
               ready ? green : warning, 1);
    }
    s.fill(360, 65, 264, 232, paper);
    s.text(376, 77, "TESSERAGRID", green);
    grid(s, state.grid, 428, 106, 2);
    s.text(376, 253, "NATIVE LIFE ENGINE", muted);
    s.text(376, 274, "64 X 64 - B3/S23", muted, 1);
    s.text(16, 306, state.pending ? "THIS APP IS NOT PORTED YET" :
           "BURROWS - APPLE TV EDITION", state.pending ? warning : green);
}

void tessera(Surface& s, const State& state) {
    s.text(16, 66, "TESSERAGRID", green);
    grid(s, state.grid, 20, 94, 3);
    s.fill(240, 92, 384, 196, paper);
    s.text(256, 108, "CONWAY LIFE", green);
    s.text(256, 139, "GENERATION", muted);
    s.number(412, 139, state.grid.generation, ink);
    s.text(256, 165, "POPULATION", muted);
    s.number(412, 165, state.grid.population, ink);
    s.text(256, 207, "SPACE - STEP", ink);
    s.text(256, 229, "R - RESET", ink);
    s.text(256, 251, "ESC - BACK", ink);
}

void resources(Surface& s, const atv_boot_info& boot) {
    s.text(16, 66, "SYSTEM RESOURCES", green);
    s.fill(16, 90, 608, 202, paper);
    s.text(32, 106, "IA-32 / APPLE TV 1", ink);
    s.text(32, 133, "FRAMEBUFFER WIDTH", muted);
    s.number(292, 133, boot.video.width, ink);
    s.text(32, 158, "FRAMEBUFFER HEIGHT", muted);
    s.number(292, 158, boot.video.height, ink);
    s.text(32, 183, "PITCH BYTES", muted);
    s.number(292, 183, boot.video.pitch, ink);
    s.text(32, 208, "RAM ALLOCATOR NOT ENABLED", warning);
    s.text(32, 235, "DISK AND NETWORK DISABLED", green);
    s.text(32, 260, "ESC - BACK", muted);
}
}

void init(State& state) {
    state.selected = 0;
    state.page = Page::desktop;
    state.pending = false;
    seed(state.grid);
}

bool key(State& state, Key k) {
    if (state.page != Page::desktop) {
        if (k == Key::escape) { state.page = Page::desktop; return true; }
        if (state.page == Page::tessera) {
            if (k == Key::step || k == Key::play) { tg_step(&state.grid); return true; }
            if (k == Key::reset) { seed(state.grid); return true; }
        }
        return false;
    }
    state.pending = false;
    unsigned old = state.selected;
    constexpr unsigned count = vega::burrows_count;
    switch (k) {
    case Key::up: state.selected = (old + count - 2) % count; break;
    case Key::down: state.selected = (old + 2) % count; break;
    case Key::left: state.selected = old ^ 1u; break;
    case Key::right: state.selected = old ^ 1u; break;
    case Key::play:
    case Key::enter:
        if (old == 0) state.page = Page::tessera;
        else if (old == 3) state.page = Page::resources;
        else state.pending = true;
        break;
    default: break;
    }
    return true;
}

bool render(const State& state, const atv_boot_info& boot,
            volatile uint32_t* pixels, size_t capacity, bool emulator_input, const InputStatus* usb) {
    uint32_t bytes;
    const auto& v = boot.video;
    if (!pixels || (uintptr_t(pixels) & 3u) ||
        !atv_video_span(&v, &bytes) || capacity < bytes ||
        v.width < 640 || v.height < 360 || state.selected >= unsigned(vega::burrows_count))
        return false;
    int w = int(v.width), h = int(v.height);
    // 5% overscan inset on each edge, then fit the 16:9 logical desktop.
    int vw = low(w * 9 / 10, (h * 9 / 10) * W / H), vh = vw * H / W;
    Surface s{pixels, w, h, int(v.pitch / 4), (w - vw) / 2,
              (h - vh) / 2, vw, vh};
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            pixels[y * s.stride + x] = outside;
    s.fill(0, 0, W, H, background);
    s.fill(0, 0, W, 51, green);
    s.text(16, 8, "VEGA/OS SUPERDELUXE", paper, 3);
    s.text(17, 35, "APPLE TV 1 / BARE METAL PREVIEW", paper, 1);
    if (state.page == Page::tessera) tessera(s, state);
    else if (state.page == Page::resources) resources(s, boot);
    else desktop(s, state);
    s.fill(0, 329, W, 31, green);
    if (usb) {
        if (!usb->dma_safe) s.text(16, 335, "USB DMA GATE REJECTED - SAFE HALT", paper, 1);
        else if (!usb->controllers) s.text(16, 335, "NO SUPPORTED UHCI - SAFE HALT", paper, 1);
        else {
            char c[] = "UHCI: 0  KBD: 0  MOUSE: 0  IR: 0  HUB: 0";
            c[6] = char('0' + low(int(usb->controllers), 9));
            c[14] = char('0' + low(int(usb->keyboards), 9));
            c[24] = char('0' + low(int(usb->mice), 9));
            c[31] = char('0' + low(int(usb->receivers), 9));
            c[39] = char('0' + low(int(usb->hubs), 9));
            s.text(16, 335, c, paper, 1);
        }
    } else s.text(16, 335, emulator_input ? "QEMU: ARROWS / ENTER / ESC" :
           "USB AND IR INPUT PENDING - SAFE HALT", paper, 1);
    s.text(16, 347, "JAMES TEMPLE - GPLV3 - NO WARRANTY", paper, 1);
    return true;
}
}
