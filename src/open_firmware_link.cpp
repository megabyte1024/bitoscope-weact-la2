/*
 * SPDX-License-Identifier: MIT
 */

#include "open_firmware_link.h"

#include <array>
#include <format>
#include <string>

namespace weact::open_firmware {

namespace {

constexpr uint32_t kTimeoutMs = 1000;
constexpr int kStaleRepliesSkippedAtMost = 4;

}

std::expected<std::vector<uint32_t>, LinkError> FirmwareLink::request(Command command,
                                                                      std::span<const uint8_t> arguments) {
  const uint8_t tag = ++tag_;
  if (auto sent = pipe_.send(encodeCommand(command, tag, arguments), kTimeoutMs); !sent.has_value()) {
    return std::unexpected(sent.error());
  }
  std::string lastProblem;
  for (int stale = 0; stale <= kStaleRepliesSkippedAtMost; ++stale) {
    std::array<uint8_t, 1024> buffer{};
    const auto received = pipe_.receive(buffer, kTimeoutMs);
    if (!received.has_value()) {
      if (!received.error().timeout) return std::unexpected(received.error());
      return std::unexpected(LinkError{
          std::format("no reply to command {:#04x} within {} ms", static_cast<uint8_t>(command), kTimeoutMs), true});
    }
    const auto reply = std::span<const uint8_t>(buffer).first(*received);
    auto words = parseReply(command, tag, reply);
    if (words.has_value()) return std::move(*words);
    lastProblem = words.error();
    if (answers(reply, command, tag)) break;
  }
  return std::unexpected(LinkError{lastProblem});
}

}
