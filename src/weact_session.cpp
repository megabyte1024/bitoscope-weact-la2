/*
 * SPDX-License-Identifier: MIT
 */

#include "weact_session.h"

#include <format>

namespace weact {

namespace {

constexpr uint32_t kConfigureReplyWaitMs = 2000;

}

std::expected<std::string, LinkError> WeactSession::connect() {
  return commands_.synchronize().transform([this](const FirmwareVersion& version) {
    return std::format("firmware {}, bootloader {}, {}", version.application, version.bootloader,
                       linkText(link_));
  });
}

bool WeactSession::chooseRate(SampleWidth width, uint64_t sampleRateMilliHz) {
  const auto code = rateCode(link_, width, sampleRateMilliHz);
  if (code.has_value()) rateCode_ = *code;
  return code.has_value();
}

std::expected<void, LinkError> WeactSession::configure(SampleWidth width, int64_t inputLevelDecivolts) {
  if (auto level = setInputLevel(commands_, inputLevelDecivolts); !level.has_value()) {
    level.error().text = std::format("input level not set: {}", level.error().text);
    return level;
  }
  const auto payload = configurePayload(width, rateCode_);
  return commands_.request(Command::configure, payload, kConfigureReplyWaitMs).transform([](const Reply&) {});
}

std::expected<void, LinkError> WeactSession::start(SampleWidth) { return commands_.send(Command::start); }

std::expected<void, LinkError> WeactSession::stop() { return commands_.send(Command::stop); }

std::string WeactSession::whyStopped(SampleWidth width) { return whyStreamStopped(commands_, width); }

}
