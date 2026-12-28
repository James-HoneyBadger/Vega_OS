// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdio>
#include <cstdint>
namespace vega {
struct BmpInfo {uint32_t offset,width,height,stride;bool top_down;};
struct WavInfo {uint32_t offset,bytes,rate;};
bool parse_bmp(FILE*,uint32_t size,BmpInfo&);
bool parse_wav(FILE*,uint32_t size,WavInfo&);
unsigned rgb_index(uint8_t r,uint8_t g,uint8_t b);
}
