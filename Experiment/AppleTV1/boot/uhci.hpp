// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "input.hpp"

namespace deluxe::usb {
using Status = InputStatus;
bool start(const atv_boot_info& info, uint32_t args_address, Status& status);
// Returns one event at most per call, with bounded waits.
bool poll(Key& event, Status& status);
}
