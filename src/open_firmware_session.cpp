/*
 * SPDX-License-Identifier: MIT
 */

#include "open_firmware_session.h"

#include <array>
#include <format>

namespace weact {

using OpenCommand = open_firmware::Command;

std::expected<std::string, LinkError> OpenFirmwareSession::connect() {
  if (auto stopped = stop(); !stopped.has_value()) return std::unexpected(stopped.error());
  const auto info = commands_.request(OpenCommand::info);
  if (!info.has_value()) return std::unexpected(info.error());
  if (info->empty()) return std::unexpected(LinkError{"device did not name its firmware version"});
  return std::format("firmware {}, {}", info->front(), linkText(link_));
}

bool OpenFirmwareSession::chooseRate(SampleWidth width, uint64_t sampleRateMilliHz) {
  const auto setting = open_firmware::settingFor(link_, width, sampleRateMilliHz);
  if (setting.has_value()) setting_ = *setting;
  return setting.has_value();
}

std::expected<void, LinkError> OpenFirmwareSession::configure(SampleWidth, int64_t inputLevelDecivolts) {
  if (auto stopped = stop(); !stopped.has_value()) return stopped;
  const std::array level{static_cast<uint8_t>(inputLevelDecivolts)};
  if (auto set = commands_.request(OpenCommand::setInputLevel, level); !set.has_value()) {
    set.error().text = std::format("input level not set: {}", set.error().text);
    return std::unexpected(set.error());
  }
  return commands_.request(OpenCommand::setClock, clockArguments(setting_)).transform([](const auto&) {});
}

std::expected<void, LinkError> OpenFirmwareSession::start(SampleWidth width) {
  return commands_.request(OpenCommand::startStream, startArguments(width, setting_)).transform([](const auto&) {});
}

std::expected<void, LinkError> OpenFirmwareSession::stop() {
  if (auto stopped = commands_.request(OpenCommand::stopStream); !stopped.has_value()) {
    return std::unexpected(stopped.error());
  }
  return usb().clearHalt(kSampleEndpoint).transform_error(linkErrorOf);
}

std::string OpenFirmwareSession::whyStopped(SampleWidth width) {
  const auto counters = commands_.request(OpenCommand::counters);
  return counters.has_value() ? open_firmware::whyStopped(*counters, width) : std::string{};
}

}
