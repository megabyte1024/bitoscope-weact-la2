/*
 * SPDX-License-Identifier: MIT
 */

#include "analyzer_session.h"

#include <format>

namespace weact {

using bitoscope::plugin::Capture;
using bitoscope::plugin::DeviceBytes;
using bitoscope::plugin::Layout;
using bitoscope::plugin::Sink;

namespace {

std::string rateText(uint64_t milliHz) {
  constexpr uint64_t kMilliHzPerKHz = 1'000'000;
  const uint64_t kiloHertz = milliHz / kMilliHzPerKHz;
  if (kiloHertz % 1000 == 0) return std::format("{} MHz", kiloHertz / 1000);
  std::string decimals = std::format("{:03}", kiloHertz % 1000);
  while (decimals.back() == '0') decimals.pop_back();
  return std::format("{}.{} MHz", kiloHertz / 1000, decimals);
}

std::expected<void, std::string> explained(const char* what, const std::expected<void, LinkError>& done) {
  if (done.has_value()) return {};
  return std::unexpected(std::format("{} capture failed: {}", what, done.error().text));
}

}

std::expected<void, std::string> AnalyzerSession::prepare(const Capture& capture, Sink& sink) {
  width_ = widthFor(capture.channelMask);
  if (!chooseRate(width_, capture.sampleRateMilliHz)) {
    return std::unexpected(std::format("channels above D7 take 2 bytes a sample: at most {} on this USB link",
                                       rateText(rates(width_).front())));
  }
  const uint32_t mask = width_ == SampleWidth::eightChannels ? 0xFFu : 0xFFFFu;
  if (!sink.setDeviceBytes(DeviceBytes{Layout::sampleMajor, mask, bytesPerSample(width_)})) {
    return std::unexpected(std::string("SDK refused sample layout"));
  }
  return {};
}

std::expected<void, std::string> AnalyzerSession::capture(const Capture& capture, Sink& sink) {
  const auto configured = configure(width_, capture.integer(kInputLevelId));
  if (!configured.has_value() && configured.error().gone) {
    sink.deviceGone(std::format("{} was disconnected", deviceName_));
    return {};
  }
  if (!configured.has_value()) return explained("configuring", configured);

  bitoscope::plugin::UsbStream stream;
  stream.device = &usb_;
  stream.endpoint = kSampleEndpoint;
  stream.drain = sendsSamplesAfterStop();
  stream.rawIo = true;
  stream.deviceName = deviceName_;
  stream.started = [this] { return explained("starting", start(width_)); };
  stream.stop = [this] { return explained("stopping", stop()); };
  stream.stalled = [this] { return whyStopped(width_); };
  bitoscope::plugin::streamUsb(sink, stream);
  return {};
}

}
