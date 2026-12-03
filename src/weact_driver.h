/*
 * SPDX-License-Identifier: MIT
 */

#ifndef WEACT_DRIVER_H
#define WEACT_DRIVER_H

#include <vector>

#include "bitoscope_driver_cpp.h"
#include "bitoscope_driver_usb_cpp.h"
#include "weact_protocol.h"

namespace weact {

bitoscope::plugin::LogicAnalyzerInfo analyzerInfo(Link link);

std::vector<bitoscope::plugin::UsbId> usbIds();

bitoscope::plugin::DriverDescription driverDescription();

}

#endif
