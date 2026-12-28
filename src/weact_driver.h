/*
 * SPDX-License-Identifier: MIT
 */

#ifndef WEACT_DRIVER_H
#define WEACT_DRIVER_H

#include <optional>
#include <string_view>
#include <vector>

#include "bitoscope_driver_cpp.h"
#include "bitoscope_driver_usb_cpp.h"
#include "weact_protocol.h"

namespace weact {

enum class Firmware { weact, open };

std::optional<Firmware> firmwareOf(std::string_view usbManufacturer, std::string_view usbProduct);

bitoscope::plugin::LogicAnalyzerInfo analyzerInfo(Link link);

bitoscope::plugin::LogicAnalyzerInfo openFirmwareAnalyzerInfo(Link link);

std::vector<bitoscope::plugin::UsbId> usbIds();

bitoscope::plugin::DriverDescription driverDescription();

}

#endif
