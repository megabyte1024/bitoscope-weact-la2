/*
 * SPDX-License-Identifier: MIT
 */

#include "weact_protocol.h"

#include <algorithm>
#include <array>
#include <format>
#include <functional>
#include <string_view>

namespace weact {

namespace {

constexpr uint8_t kReplyEchoOffset = 0x10;
constexpr uint8_t kUnknownCommandReply = 0xFA;
constexpr size_t kReplyHeaderBytes = 2;

constexpr uint64_t kCrystalMilliHz = 25'000'000'000ull;

struct TableEntry {
  uint64_t pllTimesTwo;
  uint64_t divider;
};

constexpr std::array<TableEntry, 25> kRatesInDeviceOrder{{
    {32, 2},  {30, 2},  {28, 2},  {26, 2},  {25, 2},  {24, 2},  {22, 2},  {20, 2},  {18, 2},
    {32, 4},  {30, 4},  {28, 4},  {26, 4},  {25, 4},  {24, 4},  {22, 4},  {32, 8},  {32, 10},
    {24, 10}, {32, 20}, {32, 25}, {24, 25}, {32, 50}, {24, 50}, {16, 50},
}};

constexpr uint64_t rateOf(const TableEntry& entry) {
  return kCrystalMilliHz * entry.pllTimesTwo / 2 / entry.divider;
}

static_assert(std::ranges::is_sorted(kRatesInDeviceOrder, std::ranges::greater{}, rateOf));
static_assert(rateOf(kRatesInDeviceOrder.front()) == 200'000'000'000ull);
static_assert(rateOf(kRatesInDeviceOrder.back()) == 4'000'000'000ull);

constexpr size_t kHighSpeedFirstEightChannels = 17;
constexpr size_t kHighSpeedFirstSixteenChannels = 19;

size_t firstUsableIndex(Link link, SampleWidth width) {
  if (link == Link::superSpeed) return 0;
  return width == SampleWidth::eightChannels ? kHighSpeedFirstEightChannels : kHighSpeedFirstSixteenChannels;
}

}

std::vector<uint8_t> encodeCommand(Command command, std::span<const uint8_t> payload) {
  std::vector<uint8_t> bytes{static_cast<uint8_t>(command), static_cast<uint8_t>(payload.size())};
  bytes.insert(bytes.end(), payload.begin(), payload.end());
  return bytes;
}

std::expected<Reply, std::string> parseReply(Command sent, std::span<const uint8_t> bytes) {
  const auto code = static_cast<uint8_t>(sent);
  if (bytes.size() < kReplyHeaderBytes) {
    return std::unexpected(std::format("reply to command {:#04x} has {} bytes", code, bytes.size()));
  }
  if (bytes[0] == kUnknownCommandReply) {
    return std::unexpected(std::format("device does not know command {:#04x}", code));
  }
  if (bytes[0] != static_cast<uint8_t>(code + kReplyEchoOffset)) {
    return std::unexpected(std::format("reply {:#04x} does not answer command {:#04x}", bytes[0], code));
  }
  const size_t length = bytes[1];
  if (length == 0) return std::unexpected(std::format("reply to command {:#04x} has no status byte", code));
  if (bytes.size() < kReplyHeaderBytes + length) {
    return std::unexpected(std::format("reply to command {:#04x} has {} bytes, its length byte needs {}", code,
                                       bytes.size(), kReplyHeaderBytes + length));
  }
  const uint8_t status = bytes[kReplyHeaderBytes];
  if (status != 0) {
    return std::unexpected(std::format("device refused command {:#04x} with status {:#04x}", code, status));
  }
  const auto payload = bytes.subspan(kReplyHeaderBytes + 1, length - 1);
  return Reply{{payload.begin(), payload.end()}};
}

std::expected<FirmwareVersion, std::string> parseVersion(std::span<const uint8_t> payload) {
  if (payload.size() < 2) return std::unexpected(std::format("version reply has {} bytes, needs 2", payload.size()));
  return FirmwareVersion{payload[0], payload[1]};
}

std::string_view linkText(Link link) { return link == Link::superSpeed ? "USB 3 SuperSpeed" : "USB 2.0 high speed"; }

SampleWidth widthFor(uint32_t channelMask) {
  constexpr uint32_t kEightChannelMask = 0xFF;
  return (channelMask & ~kEightChannelMask) == 0 ? SampleWidth::eightChannels : SampleWidth::sixteenChannels;
}

uint32_t bytesPerSample(SampleWidth width) { return width == SampleWidth::eightChannels ? 1 : 2; }

uint32_t channelsOf(SampleWidth width) { return width == SampleWidth::eightChannels ? 8 : 16; }

std::string slowerCaptureAdvice(SampleWidth width) {
  const std::string_view otherWay = width == SampleWidth::sixteenChannels ? " or only D0-D7" : "";
  return std::format("choose lower sample rate{}", otherWay);
}

std::vector<uint64_t> ratesFor(Link link, SampleWidth width) {
  std::vector<uint64_t> rates;
  for (size_t index = firstUsableIndex(link, width); index < kRatesInDeviceOrder.size(); ++index) {
    rates.push_back(rateOf(kRatesInDeviceOrder[index]));
  }
  return rates;
}

std::optional<uint8_t> rateCode(Link link, SampleWidth width, uint64_t sampleRateMilliHz) {
  const size_t first = firstUsableIndex(link, width);
  for (size_t index = first; index < kRatesInDeviceOrder.size(); ++index) {
    if (rateOf(kRatesInDeviceOrder[index]) == sampleRateMilliHz) return static_cast<uint8_t>(index - first);
  }
  return std::nullopt;
}

std::vector<uint8_t> configurePayload(SampleWidth width, uint8_t rateCode) {
  return {static_cast<uint8_t>(channelsOf(width)), rateCode};
}

namespace {

constexpr uint8_t kTenthsOfVoltCode = 0x80;

}

std::expected<std::vector<uint8_t>, std::string> inputLevelPayload(int64_t decivolts) {
  if (decivolts < kMinInputLevelDecivolts || decivolts > kMaxInputLevelDecivolts) {
    return std::unexpected(std::format("input level {}.{} V is outside 1.0 to 3.3 V", decivolts / 10, decivolts % 10));
  }
  return std::vector<uint8_t>{kTenthsOfVoltCode, static_cast<uint8_t>(decivolts)};
}

}
