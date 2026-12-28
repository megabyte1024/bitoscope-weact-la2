/*
 * SPDX-License-Identifier: MIT
 */

#ifndef COMMAND_PIPE_H
#define COMMAND_PIPE_H

#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string>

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

}

#endif
