; SPDX-License-Identifier: GPL-3.0-only
; PicoWare virtual machine I/O entry points; no physical GPIO or host calls.
.export badge_basic_putc, badge_basic_getc, badge_basic_exit, picoware_scan, picoware_save, picoware_load
badge_basic_putc=$F000
badge_basic_getc=$F001
badge_basic_exit=$F002
picoware_scan=$F003
picoware_save=$F004
picoware_load=$F005

.export picoware_getchar
picoware_getchar = $F006
