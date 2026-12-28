/*
 * SPDX-License-Identifier: MIT
 */

#include "open_firmware_protocol.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <string_view>

namespace weact::open_firmware {

namespace {

constexpr size_t kHeaderBytes = 4;
constexpr size_t kEndReasonCounter = 7;
constexpr uint32_t kEndNone = 0;
constexpr uint32_t kEndSamplesLost = 2;
constexpr uint8_t kResultDone = 0;
constexpr uint8_t kSamplerSource = 3;
constexpr uint8_t kPacketsPerBlock = 16;
constexpr uint8_t kSystemClock = 0;
constexpr uint64_t kMilliHzPerKiloHz = 1'000'000;

struct Rate {
  uint32_t kiloHertz;
  RateSetting setting;
};

constexpr RateSetting system400(uint8_t divider) { return {16, 0, 2, 100, divider}; }
constexpr RateSetting system300(uint8_t divider) { return {11, 0, 1, 150, divider}; }

constexpr std::array kRates{
    Rate{400'000, system400(1)},      Rate{375'000, {15, 0, 2, 93, 1}},  Rate{350'000, {14, 0, 2, 87, 1}},
    Rate{325'000, {13, 0, 2, 81, 1}}, Rate{300'000, system300(1)},       Rate{275'000, {9, 0, 1, 137, 1}},
    Rate{250'000, {7, 0, 1, 125, 1}}, Rate{225'000, {5, 0, 1, 112, 1}},  Rate{200'000, system400(2)},
    Rate{187'500, {15, 0, 2, 93, 2}}, Rate{175'000, {14, 0, 2, 87, 2}},  Rate{162'500, {13, 0, 2, 81, 2}},
    Rate{150'000, system300(2)},      Rate{137'500, {9, 0, 1, 137, 2}},  Rate{125'000, {7, 0, 1, 125, 2}},
    Rate{112'500, {5, 0, 1, 112, 2}}, Rate{100'000, system400(4)},       Rate{75'000, system300(4)},
    Rate{50'000, system400(8)},       Rate{40'000, system400(10)},       Rate{25'000, system400(16)},
    Rate{20'000, system400(20)},      Rate{10'000, system400(40)},       Rate{8'000, system400(50)},
};

constexpr uint32_t fastestKiloHertz(Link link, SampleWidth width) {
  if (link == Link::highSpeed) return width == SampleWidth::eightChannels ? 40'000 : 20'000;
  return width == SampleWidth::eightChannels ? 400'000 : 200'000;
}

uint32_t wordAt(std::span<const uint8_t> bytes, size_t offset) {
  return bytes[offset] | (uint32_t{bytes[offset + 1]} << 8) | (uint32_t{bytes[offset + 2]} << 16) |
         (uint32_t{bytes[offset + 3]} << 24);
}

}

std::vector<uint64_t> ratesFor(Link link, SampleWidth width) {
  std::vector<uint64_t> rates;
  for (const Rate& rate : kRates) {
    if (rate.kiloHertz <= fastestKiloHertz(link, width)) rates.push_back(rate.kiloHertz * kMilliHzPerKiloHz);
  }
  return rates;
}

std::optional<RateSetting> settingFor(Link link, SampleWidth width, uint64_t sampleRateMilliHz) {
  const auto found = std::ranges::find_if(kRates, [&](const Rate& rate) {
    return rate.kiloHertz <= fastestKiloHertz(link, width) && rate.kiloHertz * kMilliHzPerKiloHz == sampleRateMilliHz;
  });
  if (found == kRates.end()) return std::nullopt;
  return found->setting;
}

std::vector<uint8_t> clockArguments(const RateSetting& setting) {
  return {setting.pllMultiplierCode, setting.corePrescalerCode, setting.busPrescalerCode, setting.busMegahertz};
}

std::vector<uint8_t> startArguments(SampleWidth width, const RateSetting& setting) {
  return {kSamplerSource, kPacketsPerBlock, static_cast<uint8_t>(channelsOf(width)), kSystemClock, setting.divider};
}

std::vector<uint8_t> encodeCommand(Command command, uint8_t tag, std::span<const uint8_t> arguments) {
  std::vector<uint8_t> bytes{static_cast<uint8_t>(command), tag, 0, 0};
  bytes.insert(bytes.end(), arguments.begin(), arguments.end());
  return bytes;
}

bool answers(std::span<const uint8_t> reply, Command command, uint8_t tag) {
  return reply.size() >= kHeaderBytes && reply[0] == static_cast<uint8_t>(command) && reply[1] == tag;
}

std::expected<std::vector<uint32_t>, std::string> parseReply(Command command, uint8_t tag,
                                                             std::span<const uint8_t> bytes) {
  const auto code = static_cast<uint8_t>(command);
  if (bytes.size() < kHeaderBytes) {
    return std::unexpected(std::format("reply to command {:#04x} has {} bytes", code, bytes.size()));
  }
  if (!answers(bytes, command, tag)) {
    return std::unexpected(
        std::format("reply {:#04x} tag {} does not answer command {:#04x} tag {}", bytes[0], bytes[1], code, tag));
  }
  if (bytes[2] != kResultDone) {
    return std::unexpected(std::format("device refused command {:#04x} with result {}", code, bytes[2]));
  }
  std::vector<uint32_t> words;
  for (size_t offset = kHeaderBytes; offset + sizeof(uint32_t) <= bytes.size(); offset += sizeof(uint32_t)) {
    words.push_back(wordAt(bytes, offset));
  }
  return words;
}

std::string whyStopped(std::span<const uint32_t> counters, SampleWidth width) {
  if (counters.size() <= kEndReasonCounter || counters[kEndReasonCounter] == kEndNone) return {};
  const std::string_view reason = counters[kEndReasonCounter] == kEndSamplesLost ? "analyzer lost samples"
                                                                                 : "computer did not take samples fast enough";
  return std::format("{}: {}", reason, slowerCaptureAdvice(width));
}

}
