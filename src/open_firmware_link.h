/*
 * SPDX-License-Identifier: MIT
 */

#ifndef OPEN_FIRMWARE_LINK_H
#define OPEN_FIRMWARE_LINK_H

#include <cstdint>
#include <expected>
#include <span>
#include <vector>

#include "command_pipe.h"
#include "open_firmware_protocol.h"

namespace weact::open_firmware {

class FirmwareLink {
 public:
  explicit FirmwareLink(CommandPipe& pipe) : pipe_(pipe) {}

  std::expected<std::vector<uint32_t>, LinkError> request(Command command, std::span<const uint8_t> arguments = {});

 private:
  CommandPipe& pipe_;
  uint8_t tag_ = 0;
};

}

#endif
