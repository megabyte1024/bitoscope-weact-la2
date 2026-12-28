/*
 * SPDX-License-Identifier: MIT
 */

#ifndef WEACT_COMMAND_LINK_H
#define WEACT_COMMAND_LINK_H

#include <cstdint>
#include <expected>
#include <span>
#include <string>

#include "command_pipe.h"
#include "weact_protocol.h"

namespace weact {

class CommandLink {
 public:
  explicit CommandLink(CommandPipe& pipe) : pipe_(pipe) {}

  std::expected<FirmwareVersion, LinkError> synchronize();
  std::expected<Reply, LinkError> request(Command command, std::span<const uint8_t> payload, uint32_t replyTimeoutMs);
  std::expected<void, LinkError> send(Command command, std::span<const uint8_t> payload = {});

 private:
  CommandPipe& pipe_;
};

std::expected<void, LinkError> setInputLevel(CommandLink& link, int64_t decivolts);

std::string whyStreamStopped(CommandLink& link, SampleWidth width);

}

#endif
