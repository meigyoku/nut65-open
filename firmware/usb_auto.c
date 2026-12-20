// SPDX-License-Identifier: GPL-2.0-or-later
#include "usb_auto.h"
#include "quantum.h"
#include "usb_main.h"
#include "wireless.h"

#define CABLE_SETTLE_MS 120
#define AUTO_UNPLUG_MS 12
#define ENUMERATION_GRACE_MS 6000

static const USBConfig *usb_config;
static uint32_t cable_changed;
static bool cable_present;
static bool manual;
static bool probing;
static uint8_t previous;

static void stop_probe(void) {
    if (!probing) return;
    probing = false;
    usbDisconnectBus(&USB_DRIVER);
    usbStop(&USB_DRIVER);
    usb_power_disconnect();
}

void usb_auto_init(void) {
    // protocol_pre_init() supplies QMK's static USBConfig. usbStop() forgets
    // that pointer, but the endpoint queues stay initialized in wireless mode.
    if (USB_DRIVER.config) usb_config = USB_DRIVER.config;
    stop_probe();
    cable_changed = timer_read32();
    cable_present = false;
    manual = false;
    previous = DEVS_USB;
}

// Keep the user's last selection even when the board loses power on unplug.
uint8_t usb_auto_saved_device(uint8_t current) {
    return current == DEVS_USB ? previous : current;
}

void usb_auto_manual(void) {
    stop_probe();
    previous = DEVS_USB;
    manual = cable_present || readPin(HS_BAT_CABLE_PIN);
}

bool usb_auto_pending(void) {
    // lpwr_task runs first. Keep the guard until usb_auto_task consumes the
    // return slot, including the scan that reaches the unplug deadline.
    if (!cable_present) return previous != DEVS_USB;
    return !manual && wireless_get_current_devs() != DEVS_USB &&
           timer_elapsed32(cable_changed) < ENUMERATION_GRACE_MS;
}

void usb_auto_task(bool cable) {
    if (cable_present != cable) {
        cable_present = cable;
        cable_changed = timer_read32();
        // Don't miss a cable edge in the gap before wake interrupts are armed.
        if (lpwr_get_state() != LPWR_NORMAL) lpwr_set_state(LPWR_WAKEUP);
    }
    // Only an automatically selected USB session has a known return slot.
    // Preserve the longer filter on plug-in and on manual mode changes.
    uint32_t settle = !cable && previous != DEVS_USB ? AUTO_UNPLUG_MS : CABLE_SETTLE_MS;
    if (timer_elapsed32(cable_changed) < settle) return;

    uint8_t current = wireless_get_current_devs();
    if (!cable) {
        stop_probe();
        manual = false;
        uint8_t restore = previous;
        previous = DEVS_USB;
        if (current == DEVS_USB && restore != DEVS_USB) {
            wireless_devs_change(DEVS_USB, restore, false);
        }
        return;
    }

    if (manual || current == DEVS_USB) return;
    if (lpwr_get_state() != LPWR_NORMAL) {
        stop_probe();
        return;
    }

    if (!probing) {
        // USB was stopped by the OEM transport. Start only the peripheral,
        // not the USB keyboard transport. A charger must not interrupt typing.
        if (USB_DRIVER.state == USB_STOP) {
            if (!usb_config) return;
            usb_power_connect();
            if (usbStart(&USB_DRIVER, usb_config) != MSG_OK) {
                usb_power_disconnect();
                manual = true;
                return;
            }
            usbConnectBus(&USB_DRIVER);
        }
        probing = true;
    }

    // ChibiOS enters USB_ACTIVE after the host's nonzero SET_CONFIGURATION.
    if (USB_DRIVER.state == USB_ACTIVE && USB_DRIVER.configuration != 0) {
        probing = false;
        previous = current;
        wireless_devs_change(current, DEVS_USB, false);
    }
}
