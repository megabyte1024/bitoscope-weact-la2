/*
 * SPDX-License-Identifier: MIT
 */

#ifndef USB_COMMAND_PIPE_H
#define USB_COMMAND_PIPE_H

#include "bitoscope_driver_usb_cpp.h"
#include "command_pipe.h"

namespace weact {

LinkError linkErrorOf(const bitoscope::plugin::UsbError& error);

class UsbCommandPipe final : public CommandPipe {
 public:
  explicit UsbCommandPipe(bitoscope::plugin::UsbDevice& usb) : usb_(usb) {}

  std::expected<void, LinkError> send(std::span<const uint8_t> bytes, uint32_t timeoutMs) override;
  std::expected<size_t, LinkError> receive(std::span<uint8_t> bytes, uint32_t timeoutMs) override;

 private:
  bitoscope::plugin::UsbDevice& usb_;
};

}

#endif
