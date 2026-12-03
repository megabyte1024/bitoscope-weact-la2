/*
 * SPDX-License-Identifier: MIT
 */

#ifndef WEACT_COMMAND_LINK_H
#define WEACT_COMMAND_LINK_H

#include <cstdint>
#include <expected>
#include <span>
#include <string>

#include "weact_protocol.h"

namespace weact {

struct LinkError {
  std::string text;
  bool timeout = false;
  bool gone = false;
};

class CommandPipe {
 public:
  virtual ~CommandPipe() = default;
  virtual std::expected<void, LinkError> send(std::span<const uint8_t> bytes, uint32_t timeoutMs) = 0;
  virtual std::expected<size_t, LinkError> receive(std::span<uint8_t> bytes, uint32_t timeoutMs) = 0;
};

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

}

#endif
