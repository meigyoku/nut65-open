// SPDX-License-Identifier: GPL-2.0-or-later
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

enum { DEVS_USB, DEVS_BT1, DEVS_BT2, DEVS_BT3, DEVS_2G4 = 6 };
enum { USB_STOP, USB_READY, USB_SELECTED, USB_ACTIVE, USB_SUSPENDED };
enum { LPWR_NORMAL, LPWR_PRESLEEP, LPWR_STOP, LPWR_WAKEUP };
enum { MSG_OK = 0, HS_BAT_CABLE_PIN = 7 };
typedef int USBConfig;
typedef struct {
    int state, configuration;
    const USBConfig *config;
} USBDriver;

static USBDriver USB_DRIVER;
static const USBConfig config = 1;
static uint32_t now;
static uint8_t mode;
static bool vbus, pullup, fail;
static int changes, starts, sleep_state;
static uint32_t timer_read32(void) { return now; }
static uint32_t timer_elapsed32(uint32_t start) { return now - start; }
static bool readPin(int pin) { assert(pin == HS_BAT_CABLE_PIN); return vbus; }
static int lpwr_get_state(void) { return sleep_state; }
static void lpwr_set_state(int value) { sleep_state = value; }
static uint8_t wireless_get_current_devs(void) { return mode; }
static void usb_power_connect(void) { pullup = true; }
static void usb_power_disconnect(void) { pullup = false; }
static void usbConnectBus(USBDriver *driver) { assert(driver->state == USB_READY); }
static void usbDisconnectBus(USBDriver *driver) { assert(driver == &USB_DRIVER); }
static void usbStop(USBDriver *driver) { *driver = (USBDriver){.state = USB_STOP}; }
static int usbStart(USBDriver *driver, const USBConfig *cfg) {
    assert(driver->state == USB_STOP && cfg == &config && pullup);
    starts++;
    if (fail) return -1;
    driver->state = USB_READY;
    driver->config = cfg;
    return MSG_OK;
}
static void wireless_devs_change(uint8_t old, uint8_t next, bool reset) {
    assert(mode == old && !reset);
    if (next == DEVS_USB) {
        assert(vbus && USB_DRIVER.state == USB_ACTIVE && USB_DRIVER.configuration);
    } else {
        usbStop(&USB_DRIVER);
        usb_power_disconnect();
    }
    mode = next;
    changes++;
}

#include "../firmware/usb_auto.c"

static void tick(uint32_t ms, bool cable) {
    now += ms;
    vbus = cable;
    usb_auto_task(cable);
}
static void plug(void) {
    tick(0, true);
    tick(200, true);
}
static void unplug(void) {
    tick(0, false);
    tick(200, false);
}
static void configure(void) {
    USB_DRIVER.state = USB_ACTIVE;
    USB_DRIVER.configuration = 1;
    tick(1, true);
}
int main(void) {
    now = UINT32_MAX - 100;
    USB_DRIVER.config = &config;
    usb_auto_init();
    usbStop(&USB_DRIVER);
    mode = DEVS_BT2;
    tick(0, true);
    tick(40, false);
    tick(10, true);
    tick(100, true);
    assert(starts == 0 && usb_auto_pending());
    tick(25, true); // timer wrapped
    assert(starts == 1 && mode == DEVS_BT2);
    tick(60000, true); // charger
    assert(!usb_auto_pending() && mode == DEVS_BT2 && changes == 0);
    unplug();
    assert(!pullup && mode == DEVS_BT2 && changes == 0);

    plug();
    USB_DRIVER.state = USB_SELECTED;
    tick(1, true);
    USB_DRIVER.state = USB_ACTIVE;
    tick(1, true);
    assert(!changes); // address or zero configuration is insufficient
    configure();
    assert(mode == DEVS_USB && changes == 1 && usb_auto_saved_device(mode) == DEVS_BT2);
    USB_DRIVER.state = USB_SUSPENDED;
    tick(20000, true);
    tick(5, false);
    tick(11, false);
    assert(usb_auto_pending() && mode == DEVS_USB);
    tick(0, true); // brief loss of VBUS
    assert(!usb_auto_pending() && mode == DEVS_USB && changes == 1);
    now = UINT32_MAX - 6;
    tick(0, false);
    tick(11, false);
    assert(mode == DEVS_USB && usb_auto_pending());
    ++now;
    assert(usb_auto_pending()); // lpwr_task runs before usb_auto_task.
    tick(0, false);
    assert(mode == DEVS_BT2 && changes == 2 && !usb_auto_pending());
    tick(1, true);
    tick(119, true);
    assert(!pullup && mode == DEVS_BT2);
    tick(1, true);
    assert(pullup && mode == DEVS_BT2);
    unplug();

    mode = DEVS_2G4;
    plug();
    usb_auto_manual(); // Fn+R while waiting
    assert(!pullup);
    tick(9999, true);
    assert(!pullup && mode == DEVS_2G4);
    unplug();
    plug();
    configure();
    assert(usb_auto_saved_device(mode) == DEVS_2G4);
    usb_auto_manual(); // select a different radio while connected
    wireless_devs_change(mode, DEVS_BT3, false);
    tick(9999, true);
    assert(!pullup && mode == DEVS_BT3);
    unplug();
    assert(mode == DEVS_BT3);

    sleep_state = LPWR_PRESLEEP;
    tick(0, true);
    assert(sleep_state == LPWR_WAKEUP);
    sleep_state = LPWR_NORMAL;
    tick(200, true);
    assert(pullup && usb_auto_pending());
    sleep_state = LPWR_PRESLEEP;
    tick(10000, true);
    assert(!pullup);
    sleep_state = LPWR_NORMAL;
    tick(0, true);
    assert(pullup);
    configure();
    tick(0, false);
    tick(11, false);
    assert(mode == DEVS_USB && usb_auto_pending());
    usb_auto_manual(); // Fn+T explicitly selects wired
    assert(usb_auto_saved_device(mode) == DEVS_USB && !usb_auto_pending());
    unplug();
    assert(mode == DEVS_USB);

    wireless_devs_change(mode, DEVS_BT1, false);
    fail = true;
    plug();
    int last = starts;
    tick(100, true);
    assert(mode == DEVS_BT1 && !pullup && starts == last);
    fail = false;
    unplug();
    plug();
    configure();
    assert(mode == DEVS_USB && usb_auto_saved_device(mode) == DEVS_BT1);
    tick(0, false);
    tick(12, false);
    assert(mode == DEVS_BT1 && !pullup);
    puts("Automatic USB return at 12 ms, bounce, wrap, manual override and 120 ms replug OK");
    puts("USB auto-selection tests passed");
}
