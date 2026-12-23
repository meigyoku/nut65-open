// SPDX-License-Identifier: GPL-2.0-or-later
// Stand-in for a board that returns a valid VIA read. Real Raw HID routing.
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
bool nut_storage_fault;
#define RAW_ENABLE 1
#define RAW_EPSIZE 32
#define USB_ACTIVE 1
#define USB_ENDPOINT_IN_RAW 3
static struct {int state;} USB_DRIVER;
static void send_report(unsigned ep, uint8_t *data, uint8_t n){assert(false);}
#include "md_raw.c"
void raw_hid_receive(uint8_t *data,uint8_t len) {
    assert(data[0]==1 && len==32);
    data[1]=0; data[2]=12;
    replaced_hid_send(data,len);
}
