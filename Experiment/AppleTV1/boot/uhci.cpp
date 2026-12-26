// SPDX-License-Identifier: GPL-3.0-only
#include "uhci.hpp"

namespace deluxe::usb {
namespace {
using input::Kind;
constexpr unsigned MAX = 4;
constexpr uint32_t END = 1, ACTIVE = 1u << 23, NAK = 1u << 19;
constexpr uint32_t FAILED = 0x7E0000u & ~NAK;
constexpr uint8_t IN = 0x69, OUT = 0xE1, SETUP = 0x2D;
constexpr uint16_t RUN = 1, HALTED = 0x20;
constexpr unsigned CMD = 0, STS = 2, INTR = 4, FRNUM = 6, FLBASE = 8;
constexpr unsigned PORT = 0x10;
struct alignas(16) QH { volatile uint32_t head, element, pad[2]; };
struct alignas(16) TD { volatile uint32_t next, status, token, buffer; };
struct alignas(4096) DMA {
    volatile uint32_t frame[1024];
    QH qh;
    TD td;
    uint8_t buffer[64];
};
// File-backed, owned by the loaded image, never heap-allocated.
__attribute__((section(".data.usb"))) DMA dma[MAX] = {};
struct Device {
    input::Device hid{};
    input::ReportState reports{};
    uint8_t address{}, ep0{8}, toggle{};
    uint32_t due{};
    bool connected{}, low{};
};
struct Controller {
    uint32_t pci{};
    uint16_t io{};
    uint16_t frame{};
    uint32_t ms{};
    bool active{};
    Device ports[2]{};
};
__attribute__((section(".data.usb"))) Controller hosts[MAX] = {};
unsigned count __attribute__((section(".data.usb"))) = 0;
extern "C" char atv_image_end;

inline void barrier() { asm volatile("" ::: "memory"); }
inline uint16_t in16(uint16_t p) { uint16_t v; asm volatile("inw %1,%0":"=a"(v):"Nd"(p)); return v; }
inline uint32_t in32(uint16_t p) { uint32_t v; asm volatile("inl %1,%0":"=a"(v):"Nd"(p)); return v; }
inline void out16(uint16_t p,uint16_t v) { asm volatile("outw %0,%1"::"a"(v),"Nd"(p):"memory"); }
inline void out32(uint16_t p,uint32_t v) { asm volatile("outl %0,%1"::"a"(v),"Nd"(p):"memory"); }
inline uint32_t phys(const volatile void* p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }
inline uint32_t readpci(uint32_t dev, unsigned reg) {
    out32(0xCF8, dev | (reg & 0xFCu)); return in32(0xCFC);
}
inline void writepci16(uint32_t dev, unsigned reg, uint16_t data) {
    out32(0xCF8, dev | (reg & 0xFCu)); out16(uint16_t(0xCFC + (reg & 2u)), data);
}
inline unsigned port_reg(const Controller& c, unsigned port) { return c.io + PORT + port * 2; }
uint32_t now(Controller& c) {
    unsigned frame = in16(c.io + FRNUM) & 0x7FFu;
    c.ms += (frame - c.frame) & 0x7FFu;
    c.frame = uint16_t(frame);
    return c.ms;
}
bool wait(Controller& c, unsigned ms) {
    uint32_t begin = now(c);
    for (unsigned spins = 0; spins < 3000000; ++spins) {
        if (uint32_t(now(c) - begin) >= ms) return true;
        if (in16(c.io + STS) & (HALTED | 0x18)) return false;
        asm volatile("pause");
    }
    return false;
}
bool stop(Controller& c) {
    out16(c.io + CMD, 0);
    for (unsigned spins = 0; spins < 100000; ++spins)
        if (in16(c.io + STS) & HALTED) return true;
    return false;
}
void disable(Controller& c) {
    // Disable bus mastering even if the controller does not acknowledge stop.
    stop(c);
    writepci16(c.pci, 4, uint16_t(readpci(c.pci, 4)) & ~4u);
    c.active = false;
    for (auto& d : c.ports) d.hid = {};
}

bool dma_valid(const atv_boot_info& info, uint32_t args) {
    uint32_t cr0; asm volatile("mov %%cr0,%0":"=r"(cr0));
    if (cr0 & 0x80000000u) return false; // no assumed virtual-to-physical mappings
    uint32_t end = phys(&atv_image_end);
    if (info.kernel_addr != 0x100000u || end <= info.kernel_addr ||
        info.kernel_bytes < end - info.kernel_addr ||
        !atv_ram_range(info.kernel_addr, info.kernel_bytes) ||
        phys(dma) < info.kernel_addr || phys(dma) > end - sizeof dma ||
        (phys(dma) & 4095u) || !atv_map_metadata_valid(&info))
        return false;
    uint32_t image_end = info.kernel_addr + info.kernel_bytes;
    if ((args < image_end && info.kernel_addr < args + ATV_BOOTARGS_MIN) ||
        (info.map_addr < image_end && info.kernel_addr < info.map_addr + info.map_bytes))
        return false;
    // Only accept a loader-owned EFI descriptor that contains the image.
    // No guesses about allocatable RAM or DMA addresses outside the image.
    const auto* map = reinterpret_cast<const uint8_t*>(info.map_addr);
    auto le32 = [](const uint8_t* p) {
        return uint32_t(p[0]) | uint32_t(p[1]) << 8 |
               uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
    };
    bool covered = false;
    for (unsigned off = 0; off < info.map_bytes; off += info.map_stride) {
        const uint8_t* p = map + off;
        uint32_t kind = le32(p), lo = le32(p + 8), pages = le32(p + 24);
        if (le32(p + 12)) continue; // above 4 GiB, cannot overlap image
        if (le32(p + 28) || !pages || pages > 0x100000u || (lo & 4095u))
            return false;
        uint64_t hi = uint64_t(lo) + uint64_t(pages) * 4096u;
        if (lo < image_end && hi > info.kernel_addr) {
            if (kind != 1 && kind != 2) return false;
            if (lo <= info.kernel_addr && hi >= image_end) {
                if (covered) return false;
                covered = true;
            } else return false;
        }
    }
    return covered;
}

bool enable(unsigned i, uint32_t pci) {
    auto& c = hosts[i]; auto& m = dma[i];
    uint32_t bar = readpci(pci, 0x20);
    // I/O BAR4 only; do not probe/reassign BARs. Legacy SMI must be disabled.
    if (!(bar & 1u) || (bar & 0xFFFF0000u) || (bar & 0x1Eu) ||
        (bar & ~0x1Fu) < 0x1000u || (bar & ~0x1Fu) > 0xFFE0u ||
        (readpci(pci, 0xC0) & 0x00BFu)) return false;
    c.pci = pci; c.io = uint16_t(bar & ~0x1Fu);
    for (unsigned j = 0; j < i; ++j)
        if (hosts[j].active && hosts[j].io == c.io) return false;
    // I/O access without bus mastering until the controller has stopped.
    writepci16(pci, 4, uint16_t(readpci(pci, 4) | 1u) & ~4u);
    if (!stop(c)) return false;
    out16(c.io + INTR, 0);
    out16(c.io + CMD, 2); // host controller reset
    bool reset = false;
    for (unsigned n = 0; n < 100000; ++n)
        if (!(in16(c.io + CMD) & 2)) { reset = true; break; }
    if (!reset || !stop(c)) return false;
    m.qh.head = END; m.qh.element = END;
    m.td.next = END; m.td.status = 0;
    for (unsigned f = 0; f < 1024; ++f) m.frame[f] = phys(&m.qh) | 2;
    barrier();
    out16(c.io + STS, 0x1F);
    out16(c.io + FRNUM, 0);
    out32(c.io + FLBASE, phys(m.frame));
    writepci16(pci, 4, uint16_t(readpci(pci, 4) | 5u));
    c.frame = 0; c.ms = 0;
    out16(c.io + CMD, RUN | 0x40u); // configure flag, no interrupts
    c.active = true;
    if (!wait(c, 2)) { disable(c); return false; }
    return true;
}

// Single transaction per QH; no bulk transfers. Unlink, wait two frames
// before recycling any descriptor/buffer. Stop & disable DMA on failure
// to observe a running frame clock.
int packet(unsigned h, const Device& dev, uint8_t pid, uint8_t address,
           uint8_t ep, unsigned toggle, uint8_t* data, unsigned len, unsigned timeout) {
    auto& c = hosts[h]; auto& m = dma[h];
    if (!c.active || len > sizeof m.buffer || address > 127 || ep > 15) return -1;
    if (pid != IN) for (unsigned i = 0; i < len; ++i) m.buffer[i] = data[i];
    else for (unsigned i = 0; i < len; ++i) m.buffer[i] = 0;
    m.td.next = END;
    m.td.token = pid | (uint32_t(address) << 8) | (uint32_t(ep) << 15) |
                 (uint32_t(toggle & 1u) << 19) | ((len ? len - 1 : 0x7FFu) << 21);
    m.td.buffer = phys(m.buffer);
    m.td.status = ACTIVE | (3u << 27) | (dev.low ? 1u << 26 : 0) | 0x7FFu;
    barrier();
    m.qh.element = phys(&m.td);
    uint32_t before = now(c);
    for (unsigned spins = 0; spins < 3000000; ++spins) {
        if (!(m.td.status & ACTIVE) || uint32_t(now(c) - before) >= timeout) break;
        if (in16(c.io + STS) & (HALTED | 0x18)) break;
        asm volatile("pause");
    }
    m.qh.element = END;
    barrier();
    if (!wait(c, 2)) { disable(c); return -1; }
    uint32_t status = m.td.status;
    if (status & (FAILED | ACTIVE)) return status & ACTIVE ? -2 : -1;
    unsigned actual = ((status & 0x7FFu) + 1u) & 0x7FFu;
    if (actual > len) { disable(c); return -1; }
    if (pid == IN) for (unsigned i = 0; i < actual; ++i) data[i] = m.buffer[i];
    return int(actual);
}

int control(unsigned h, Device& dev, uint8_t type, uint8_t request,
            uint16_t value, uint16_t index, uint8_t* data, uint16_t len) {
    if (len > 512 || (len && !(type & 0x80))) return -1;
    uint8_t setup[8] = {type, request, uint8_t(value), uint8_t(value >> 8),
                        uint8_t(index), uint8_t(index >> 8), uint8_t(len), uint8_t(len >> 8)};
    if (packet(h, dev, SETUP, dev.address, 0, 0, setup, 8, 50) != 8) return -1;
    unsigned done = 0, toggle = 1;
    while (done < len) {
        unsigned want = len - done;
        if (want > dev.ep0) want = dev.ep0;
        int got = packet(h, dev, IN, dev.address, 0, toggle, data + done, want, 50);
        if (got < 0) return -1;
        done += unsigned(got); toggle ^= 1;
        if (unsigned(got) < want) break;
    }
    if (packet(h, dev, (type & 0x80) ? OUT : IN, dev.address, 0, 1,
               nullptr, 0, 50) != 0) return -1;
    return int(done);
}
bool enumerate(unsigned h, unsigned p) {
    auto& c = hosts[h]; auto& d = c.ports[p];
    unsigned port = port_reg(c, p);
    d = {};
    d.connected = (in16(port) & 1) != 0;
    if (!d.connected) return false;
    out16(port, 0x0200); // reset, keep disabled
    if (!wait(c, 50)) return false;
    out16(port, 0);
    if (!wait(c, 10)) return false;
    out16(port, 0x000E); // clear connect/enable change and enable
    if (!wait(c, 10) || (in16(port) & 5) != 5) return false;
    d.low = (in16(port) & 0x100) != 0;
    d.ep0 = 8;
    uint8_t desc[512];
    if (control(h, d, 0x80, 6, 0x0100, 0, desc, 8) != 8 ||
        desc[0] != 18 || desc[1] != 1) return false;
    unsigned max = desc[7];
    if (max != 8 && (d.low || (max != 16 && max != 32 && max != 64))) return false;
    d.ep0 = uint8_t(max);
    if (control(h, d, 0, 5, uint16_t(p + 1), 0, nullptr, 0) != 0 ||
        !wait(c, 4)) return false;
    d.address = uint8_t(p + 1);
    if (control(h, d, 0x80, 6, 0x0100, 0, desc, 18) != 18 ||
        desc[0] != 18 || desc[1] != 1 || !desc[17]) return false;
    uint16_t vendor = uint16_t(desc[8] | unsigned(desc[9]) << 8);
    uint16_t product = uint16_t(desc[10] | unsigned(desc[11]) << 8);
    // Device class other than interface-defined or HID is never configured.
    if (desc[4] != 0 && desc[4] != 3) return false;
    if (control(h, d, 0x80, 6, 0x0200, 0, desc, 9) != 9 ||
        desc[0] != 9 || desc[1] != 2) return false;
    unsigned total = desc[2] | unsigned(desc[3]) << 8;
    if (total < 9 || total > sizeof desc ||
        control(h, d, 0x80, 6, 0x0200, 0, desc, uint16_t(total)) != int(total)) return false;
    input::Device hid;
    if (!input::select_hid(desc, total, vendor, product, d.low, hid)) return false;
    if (control(h, d, 0, 9, hid.config, 0, nullptr, 0) != 0) return false;
    if (hid.kind != Kind::infrared &&
        control(h, d, 0x21, 0x0B, 0, hid.interface, nullptr, 0) != 0) return false;
    // No SET_REPORT, vendor requests, device pairing or disk commands.
    d.hid = hid;
    d.toggle = 0;
    d.due = now(c);
    return true;
}

void status_update(Status& status) {
    status.controllers = status.keyboards = status.mice = status.receivers = 0;
    for (unsigned h = 0; h < count; ++h) if (hosts[h].active) {
        ++status.controllers;
        for (auto& d : hosts[h].ports) {
            switch (d.hid.kind) {
            case Kind::keyboard: ++status.keyboards; break;
            case Kind::mouse: ++status.mice; break;
            case Kind::infrared: ++status.receivers; break;
            default: break;
            }
        }
    }
}
}

bool start(const atv_boot_info& info, uint32_t args, Status& status) {
    status = {};
    if (!dma_valid(info, args)) return false;
    status.dma_safe = true;
    count = 0;
#ifdef VEGA_USB_QEMU
    // PIIX3/PIIX4 emulator only, bus 0.
    for (unsigned slot = 0; slot < 32 && count < MAX; ++slot)
        for (unsigned fn = 0; fn < 8 && count < MAX; ++fn) {
            uint32_t pci = 0x80000000u | slot << 11 | fn << 8;
            uint32_t id = readpci(pci, 0);
            if ((id == 0x70208086u || id == 0x71128086u) &&
                (readpci(pci, 8) >> 8) == 0x0C0300u && enable(count, pci)) ++count;
        }
#else
    // Intel ICH7 Apple TV companion controllers only. No EHCI routing writes.
    for (unsigned fn = 0; fn < 4; ++fn) {
        uint32_t pci = 0x80000000u | 0x1Du << 11 | fn << 8;
        if (readpci(pci, 0) == ((0x27C8u + fn) << 16 | 0x8086u) &&
            (readpci(pci, 8) >> 8) == 0x0C0300u && enable(count, pci)) ++count;
    }
#endif
    for (unsigned h = 0; h < count; ++h)
        for (unsigned p = 0; p < 2 && hosts[h].active; ++p)
            enumerate(h, p);
    status_update(status);
    return status.controllers != 0;
}

bool poll(Key& event, Status& status) {
    bool found = false;
    for (unsigned h = 0; h < count; ++h) {
        auto& c = hosts[h];
        if (!c.active) continue;
        if (in16(c.io + STS) & (HALTED | 0x18)) { disable(c); continue; }
        for (unsigned p = 0; p < 2 && c.active; ++p) {
            auto& d = c.ports[p];
            uint16_t port = in16(port_reg(c,p));
            bool connected = (port & 1u) != 0;
            if ((port & 2u) || connected != d.connected) {
                if (connected) enumerate(h,p);
                else { out16(port_reg(c,p), 0x000A); d = {}; }
                continue;
            }
            if (found || d.hid.kind == Kind::none ||
                int32_t(now(c) - d.due) < 0) continue;
            uint8_t data[64];
            int got = packet(h,d,IN,d.address,d.hid.endpoint,d.toggle,data,d.hid.packet,2);
            d.due = now(c) + d.hid.interval;
            if (got >= 0) {
                d.toggle ^= 1;
                found = input::report(d.hid.kind,d.reports,data,size_t(got),now(c),event);
            } else if (got == -1) d.hid = {}; // fail closed on STALL/error; reconnect to retry
        }
    }
    status_update(status);
    return found;
}
}
