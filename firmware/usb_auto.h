// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <stdbool.h>
#include <stdint.h>

void    usb_auto_init(void);
void    usb_auto_task(bool cable);
void    usb_auto_manual(void);
bool    usb_auto_pending(void);
uint8_t usb_auto_saved_device(uint8_t current);
