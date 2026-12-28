/*
 * SPDX-License-Identifier: MIT
 */

#ifndef WEACT_PROTOCOL_H
#define WEACT_PROTOCOL_H

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace weact {

enum class Command : uint8_t {
  configure = 0xA0,
  setInputLevel = 0xA1,
  start = 0xA2,
  stop = 0xA3,
  readSettings = 0xA4,
  readInputLevel = 0xA5,
  version = 0xAC,
};

constexpr uint8_t kCommandEndpoint = 0x01;
constexpr uint8_t kReplyEndpoint = 0x81;
constexpr uint8_t kSampleEndpoint = 0x82;
constexpr size_t kReplyBytes = 32;

enum class Link { highSpeed, superSpeed };

std::string_view linkText(Link link);

enum class SampleWidth { eightChannels, sixteenChannels };

struct Reply {
  std::vector<uint8_t> payload;
};

struct FirmwareVersion {
  uint8_t application = 0;
  uint8_t bootloader = 0;
};

std::vector<uint8_t> encodeCommand(Command command, std::span<const uint8_t> payload);

std::expected<Reply, std::string> parseReply(Command sent, std::span<const uint8_t> bytes);

std::expected<FirmwareVersion, std::string> parseVersion(std::span<const uint8_t> payload);

SampleWidth widthFor(uint32_t channelMask);

uint32_t bytesPerSample(SampleWidth width);

uint32_t channelsOf(SampleWidth width);

std::string slowerCaptureAdvice(SampleWidth width);

std::vector<uint64_t> ratesFor(Link link, SampleWidth width);

std::optional<uint8_t> rateCode(Link link, SampleWidth width, uint64_t sampleRateMilliHz);

std::vector<uint8_t> configurePayload(SampleWidth width, uint8_t rateCode);

constexpr int64_t kMinInputLevelDecivolts = 10;
constexpr int64_t kMaxInputLevelDecivolts = 33;

std::expected<std::vector<uint8_t>, std::string> inputLevelPayload(int64_t decivolts);

}

#endif
