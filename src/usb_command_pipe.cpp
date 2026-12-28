/*
 * SPDX-License-Identifier: MIT
 */

#include "usb_command_pipe.h"

#include <format>

#include "bitoscope_driver_usb.h"
#include "bitoscope_plugin_common.h"
#include "weact_protocol.h"

namespace weact {

LinkError linkErrorOf(const bitoscope::plugin::UsbError& error) {
  return LinkError{error.text, error.status == BITOSCOPE_USB_TIMEOUT, error.status == BITOSCOPE_DEVICE_GONE};
}

std::expected<void, LinkError> UsbCommandPipe::send(std::span<const uint8_t> bytes, uint32_t timeoutMs) {
  const auto sent = usb_.bulkOut(kCommandEndpoint, bytes, timeoutMs);
  if (!sent.has_value()) return std::unexpected(linkErrorOf(sent.error()));
  if (*sent != bytes.size()) {
    return std::unexpected(LinkError{std::format("command sent {} of {} bytes", *sent, bytes.size())});
  }
  return {};
}

std::expected<size_t, LinkError> UsbCommandPipe::receive(std::span<uint8_t> bytes, uint32_t timeoutMs) {
  const auto received = usb_.bulkIn(kReplyEndpoint, bytes, timeoutMs);
  if (!received.has_value()) return std::unexpected(linkErrorOf(received.error()));
  return *received;
}

}
