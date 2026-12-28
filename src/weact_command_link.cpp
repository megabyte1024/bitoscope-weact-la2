/*
 * SPDX-License-Identifier: MIT
 */

#include "weact_command_link.h"

#include <array>
#include <format>

namespace weact {

namespace {

constexpr uint32_t kSendTimeoutMs = 1000;
constexpr uint32_t kStaleReplyWaitMs = 20;
constexpr int kStaleRepliesReadAtMost = 8;
constexpr uint32_t kVersionReplyWaitMs = 300;
constexpr int kVersionRequests = 3;

}

std::expected<FirmwareVersion, LinkError> CommandLink::synchronize() {
  std::array<uint8_t, 512> buffer{};
  for (int stale = 0; stale < kStaleRepliesReadAtMost; ++stale) {
    const auto received = pipe_.receive(buffer, kStaleReplyWaitMs);
    if (!received.has_value()) {
      if (received.error().timeout) break;
      return std::unexpected(received.error());
    }
  }
  // WHY: Device keeps USB data toggles over SET_CONFIGURATION and halt clears: first command or reply may be lost.
  for (int attempt = 0; attempt < kVersionRequests; ++attempt) {
    if (auto sent = send(Command::version); !sent.has_value()) return std::unexpected(sent.error());
    const auto received = pipe_.receive(buffer, kVersionReplyWaitMs);
    if (!received.has_value()) {
      if (received.error().timeout) continue;
      return std::unexpected(received.error());
    }
    const auto reply = parseReply(Command::version, std::span(buffer).first(*received));
    if (!reply.has_value()) continue;
    const auto version = parseVersion(reply->payload);
    if (!version.has_value()) return std::unexpected(LinkError{version.error()});
    return *version;
  }
  return std::unexpected(LinkError{std::format("no reply to {} version requests", kVersionRequests), true});
}

std::expected<Reply, LinkError> CommandLink::request(Command command, std::span<const uint8_t> payload,
                                                     uint32_t replyTimeoutMs) {
  if (auto sent = send(command, payload); !sent.has_value()) return std::unexpected(sent.error());
  std::array<uint8_t, 512> buffer{};
  const auto received = pipe_.receive(buffer, replyTimeoutMs);
  if (!received.has_value()) {
    if (received.error().timeout) {
      return std::unexpected(LinkError{
          std::format("no reply to command {:#04x} within {} ms", static_cast<uint8_t>(command), replyTimeoutMs),
          true});
    }
    return std::unexpected(received.error());
  }
  auto reply = parseReply(command, std::span(buffer).first(*received));
  if (!reply.has_value()) return std::unexpected(LinkError{reply.error()});
  return std::move(*reply);
}

std::expected<void, LinkError> setInputLevel(CommandLink& link, int64_t decivolts) {
  constexpr uint32_t kReplyWaitMs = 1000;
  const auto payload = inputLevelPayload(decivolts);
  if (!payload.has_value()) return std::unexpected(LinkError{payload.error()});
  if (auto set = link.request(Command::setInputLevel, *payload, kReplyWaitMs); !set.has_value()) {
    return std::unexpected(set.error());
  }
  const auto read = link.request(Command::readInputLevel, {}, kReplyWaitMs);
  if (!read.has_value()) return std::unexpected(read.error());
  if (read->payload.size() < 2 || read->payload[0] != (*payload)[0] || read->payload[1] != (*payload)[1]) {
    const unsigned kept = (read->payload.size() > 0 ? read->payload[0] << 8 : 0) |
                          (read->payload.size() > 1 ? read->payload[1] : 0);
    const unsigned wanted = ((*payload)[0] << 8) | (*payload)[1];
    return std::unexpected(
        LinkError{std::format("device kept input level code {:#06x} instead of {:#06x}", kept, wanted)});
  }
  return {};
}

std::string whyStreamStopped(CommandLink& link, SampleWidth width) {
  const bool stoppedByFullMemory = link.request(Command::version, {}, kVersionReplyWaitMs).has_value();
  if (!stoppedByFullMemory) return {};
  return std::format("analyzer memory filled up, samples were not sent fast enough: {}", slowerCaptureAdvice(width));
}

std::expected<void, LinkError> CommandLink::send(Command command, std::span<const uint8_t> payload) {
  const auto bytes = encodeCommand(command, payload);
  return pipe_.send(bytes, kSendTimeoutMs);
}

}
