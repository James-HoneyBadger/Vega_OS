// SPDX-License-Identifier: GPL-3.0-only
#pragma once
extern "C" {
#include "console.h"
}
#include "../../../main/burrows_session.hpp"
#include "../../../apps/tesseragrid/engine.h"

namespace deluxe {
enum class Key { up, down, left, right, enter, escape, step, reset, play };
enum class Page { desktop, tessera, resources };

struct State {
    unsigned selected = 0;
    Page page = Page::desktop;
    tg_grid grid = {};
    bool pending = false;
};

struct InputStatus {
    unsigned controllers{}, keyboards{}, mice{}, receivers{};
    bool dma_safe{};
    unsigned hubs{};
};

void init(State& state);
bool key(State& state, Key key);
// Framebuffer capacity includes pitch; unsupported resolutions fail closed.
bool render(const State& state, const atv_boot_info& boot,
            volatile uint32_t* pixels, size_t capacity, bool emulator_input,
            const InputStatus* usb = nullptr);
}
