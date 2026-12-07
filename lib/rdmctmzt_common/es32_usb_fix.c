/* Copyright 2026 rafale77
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Fix for the ES32 (FS026) USB low-level driver's SET_ADDRESS handling,
 * applied with linker wraps so the ChibiOS-Contrib submodule stays untouched.
 *
 * The driver runs in USB_EARLY_SET_ADDRESS mode. For a request without a data
 * stage it arms the status stage in hardware as soon as the SETUP arrives
 * (CSR0 = RXRDYC | DATAEND), then ChibiOS calls usb_lld_set_address(), which
 * busy-waits ~10000 loop iterations (about 2 ms, but the real time depends on
 * code placement in flash) before writing FADDR, and only after that
 * usbSetupTransfer() arms the status stage a second time (TXRDY | DATAEND).
 * When the host completes the status stage during the busy-wait, that second
 * zero-length packet stays armed: the next request at the new address
 * (GET_DESCRIPTOR) then cannot be answered because EP0 still holds TXRDY, the
 * host retries, resets and finally gives up with the device stuck in the
 * "address assigned" state. Whether it happens depends on the build and the
 * host's timing, which made the failure look random.
 *
 * Fix: usb_lld_set_address() only records the address, so the status stage is
 * armed immediately like for every other no-data request; the address is
 * written to FADDR as soon as the status stage has completed (the next
 * _usb_ep0in() that leaves EP0 waiting for a SETUP). A bus reset drops a
 * pending address.
 *
 * Needs, in rules.mk:
 *   EXTRALDFLAGS += -Wl,--wrap=usb_lld_set_address -Wl,--wrap=_usb_ep0in -Wl,--wrap=_usb_reset
 */
#include "hal.h"

static volatile bool    es_addr_pending = false;
static volatile uint8_t es_addr_value   = 0;

void __real__usb_ep0in(USBDriver *usbp, usbep_t ep);
void __real__usb_reset(USBDriver *usbp);

void __wrap_usb_lld_set_address(USBDriver *usbp) {
    es_addr_value   = usbp->address;
    es_addr_pending = true;
}

void __wrap__usb_ep0in(USBDriver *usbp, usbep_t ep) {
    __real__usb_ep0in(usbp, ep);
    if (es_addr_pending && usbp->ep0state == USB_EP0_STP_WAITING) {
        es_addr_pending = false;
        USB->FADDR      = es_addr_value;
    }
}

void __wrap__usb_reset(USBDriver *usbp) {
    es_addr_pending = false;
    __real__usb_reset(usbp);
}
