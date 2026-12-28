/*
 * SPDX-License-Identifier: MIT
 */

#ifndef OPEN_FIRMWARE_PROTOCOL_H
#define OPEN_FIRMWARE_PROTOCOL_H

#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "weact_protocol.h"

namespace weact::open_firmware {

enum class Command : uint8_t {
  info = 0x01,
  setClock = 0x02,
  startStream = 0x03,
  stopStream = 0x04,
  counters = 0x05,
  setInputLevel = 0x08,
};

struct RateSetting {
  uint8_t pllMultiplierCode = 0;
  uint8_t corePrescalerCode = 0;
  uint8_t busPrescalerCode = 0;
  uint8_t busMegahertz = 0;
  uint8_t divider = 0;
};

std::vector<uint64_t> ratesFor(Link link, SampleWidth width);

std::optional<RateSetting> settingFor(Link link, SampleWidth width, uint64_t sampleRateMilliHz);

std::vector<uint8_t> clockArguments(const RateSetting& setting);

std::vector<uint8_t> startArguments(SampleWidth width, const RateSetting& setting);

std::vector<uint8_t> encodeCommand(Command command, uint8_t tag, std::span<const uint8_t> arguments);

bool answers(std::span<const uint8_t> reply, Command command, uint8_t tag);

std::expected<std::vector<uint32_t>, std::string> parseReply(Command command, uint8_t tag,
                                                             std::span<const uint8_t> bytes);

std::string whyStopped(std::span<const uint32_t> counters, SampleWidth width);

}

#endif
