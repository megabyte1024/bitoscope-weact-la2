/*
 * SPDX-License-Identifier: MIT
 */

#include "weact_driver.h"

#include <libusb.h>

#include <array>
#include <format>
#include <memory>
#include <optional>
#include <string>

#include "bitoscope_driver_usb.h"
#include "bitoscope_driver_usb_cpp.h"
#include "bitoscope_plugin_common.h"
#include "weact_command_link.h"
#include "weact_protocol.h"

namespace weact {

namespace {

using bitoscope::plugin::Capture;
using bitoscope::plugin::Device;
using bitoscope::plugin::DeviceBytes;
using bitoscope::plugin::DeviceFailure;
using bitoscope::plugin::DeviceProblem;
using bitoscope::plugin::FoundDevice;
using bitoscope::plugin::Layout;
using bitoscope::plugin::LogicAnalyzerInfo;
using bitoscope::plugin::Sink;
using bitoscope::plugin::UsbDevice;
using bitoscope::plugin::UsbError;
using bitoscope::plugin::UsbSpeed;

constexpr uint16_t kVendorId = 0x1A86;
constexpr uint16_t kProductId = 0x5537;
constexpr uint8_t kInterface = 0;
constexpr uint32_t kNumChannels = 16;
constexpr uint32_t kConfigureReplyWaitMs = 2000;
constexpr const char* kDeviceName = "WeAct Studio Logic Analyzer V2";
constexpr const char* kUsbManufacturer = "WeAct Studio";
constexpr const char* kUsbProduct = "Logic Analyzer V2";
constexpr const char* kInputLevelId = "input_level";

std::optional<Link> linkOf(UsbSpeed speed) {
  switch (speed) {
    case UsbSpeed::high:
      return Link::highSpeed;
    case UsbSpeed::super:
    case UsbSpeed::superPlus:
      return Link::superSpeed;
    default:
      return std::nullopt;
  }
}

std::string rateText(uint64_t milliHz) {
  constexpr uint64_t kMilliHzPerKHz = 1'000'000;
  const uint64_t kiloHertz = milliHz / kMilliHzPerKHz;
  if (kiloHertz % 1000 == 0) return std::format("{} MHz", kiloHertz / 1000);
  std::string decimals = std::format("{:03}", kiloHertz % 1000);
  while (decimals.back() == '0') decimals.pop_back();
  return std::format("{}.{} MHz", kiloHertz / 1000, decimals);
}

std::string serialNumberOf(const UsbDevice& usb) {
  auto* handle = static_cast<libusb_device_handle*>(usb.libusbHandle());
  libusb_device_descriptor descriptor{};
  if (handle == nullptr || libusb_get_device_descriptor(libusb_get_device(handle), &descriptor) != 0 ||
      descriptor.iSerialNumber == 0) {
    return {};
  }
  std::array<unsigned char, 128> text{};
  const int length = libusb_get_string_descriptor_ascii(handle, descriptor.iSerialNumber, text.data(),
                                                        static_cast<int>(text.size()));
  if (length <= 0) return {};
  return std::string(reinterpret_cast<const char*>(text.data()), static_cast<size_t>(length));
}

class UsbCommandPipe : public CommandPipe {
 public:
  explicit UsbCommandPipe(UsbDevice& usb) : usb_(usb) {}

  std::expected<void, LinkError> send(std::span<const uint8_t> bytes, uint32_t timeoutMs) override {
    const auto sent = usb_.bulkOut(kCommandEndpoint, bytes, timeoutMs);
    if (!sent.has_value()) return std::unexpected(errorOf(sent.error()));
    if (*sent != bytes.size()) {
      return std::unexpected(LinkError{std::format("command sent {} of {} bytes", *sent, bytes.size())});
    }
    return {};
  }

  std::expected<size_t, LinkError> receive(std::span<uint8_t> bytes, uint32_t timeoutMs) override {
    const auto received = usb_.bulkIn(kReplyEndpoint, bytes, timeoutMs);
    if (!received.has_value()) return std::unexpected(errorOf(received.error()));
    return *received;
  }

 private:
  static LinkError errorOf(const UsbError& error) {
    return LinkError{error.text, error.status == BITOSCOPE_USB_TIMEOUT, error.status == BITOSCOPE_DEVICE_GONE};
  }

  UsbDevice& usb_;
};


class WeactSession : public bitoscope::plugin::Session, public bitoscope::plugin::LogicAnalyzer {
 public:
  WeactSession(UsbDevice usb, Link link) : usb_(std::move(usb)), link_(link), pipe_(usb_), commands_(pipe_) {}

  std::expected<FirmwareVersion, LinkError> synchronize() { return commands_.synchronize(); }

  bitoscope::plugin::LogicAnalyzer* logicAnalyzer() override { return this; }

  std::expected<void, std::string> prepare(const Capture& capture, Sink& sink) override {
    width_ = widthFor(capture.channelMask);
    const auto code = rateCode(link_, width_, capture.sampleRateMilliHz);
    if (!code.has_value()) {
      return std::unexpected(std::format("channels above D7 take 2 bytes a sample: at most {} on this USB link",
                                         rateText(ratesFor(link_, width_).front())));
    }
    rateCode_ = *code;
    const uint32_t mask = width_ == SampleWidth::eightChannels ? 0xFFu : 0xFFFFu;
    if (!sink.setDeviceBytes(DeviceBytes{Layout::sampleMajor, mask, bytesPerSample(width_)})) {
      return std::unexpected(std::string("SDK refused sample layout"));
    }
    return {};
  }

  std::expected<void, std::string> capture(const Capture& capture, Sink& sink) override {
    if (const auto level = setInputLevel(commands_, capture.integer(kInputLevelId)); !level.has_value()) {
      if (level.error().gone) {
        sink.deviceGone(std::format("{} was disconnected", kDeviceName));
        return {};
      }
      return std::unexpected(std::format("setting input level failed: {}", level.error().text));
    }
    const auto payload = configurePayload(width_, rateCode_);
    const auto configured = commands_.request(Command::configure, payload, kConfigureReplyWaitMs);
    if (!configured.has_value()) {
      if (configured.error().gone) {
        sink.deviceGone(std::format("{} was disconnected", kDeviceName));
        return {};
      }
      return std::unexpected(std::format("configuring capture failed: {}", configured.error().text));
    }

    bitoscope::plugin::UsbStream stream;
    stream.device = &usb_;
    stream.endpoint = kSampleEndpoint;
    stream.drain = true;
    stream.deviceName = kDeviceName;
    stream.started = [this]() -> std::expected<void, std::string> {
      if (auto sent = commands_.send(Command::start); !sent.has_value()) {
        return std::unexpected(std::format("starting capture failed: {}", sent.error().text));
      }
      return {};
    };
    stream.stop = [this]() -> std::expected<void, std::string> {
      if (auto sent = commands_.send(Command::stop); !sent.has_value()) {
        return std::unexpected(std::format("stopping capture failed: {}", sent.error().text));
      }
      return {};
    };
    bitoscope::plugin::streamUsb(sink, stream);
    return {};
  }

 private:
  UsbDevice usb_;
  Link link_;
  UsbCommandPipe pipe_;
  CommandLink commands_;
  SampleWidth width_ = SampleWidth::eightChannels;
  uint8_t rateCode_ = 0;
};

std::expected<std::pair<UsbDevice, Link>, DeviceFailure> openWithLink(const FoundDevice& found) {
  auto usb = UsbDevice::open(found);
  if (!usb.has_value()) return std::unexpected(usb.error());
  const auto link = linkOf(usb->speed());
  if (!link.has_value()) {
    return std::unexpected(DeviceFailure{DeviceProblem::notSupported,
                                         std::format("{} needs USB 2.0 high speed or faster", kDeviceName)});
  }
  return std::pair{std::move(*usb), *link};
}

std::expected<void, DeviceFailure> identify(const FoundDevice& found, Device& device) {
  auto opened = openWithLink(found);
  if (!opened.has_value()) return std::unexpected(opened.error());
  auto& [usb, link] = *opened;
  device.setName(kDeviceName);
  if (const auto serial = serialNumberOf(usb); !serial.empty()) device.setSerialNumber(serial);
  if (auto added = device.add(analyzerInfo(link)); !added.has_value()) {
    return std::unexpected(DeviceFailure{DeviceProblem::other, added.error()});
  }
  return {};
}

std::expected<std::unique_ptr<bitoscope::plugin::Session>, DeviceFailure> open(const FoundDevice& found,
                                                                                Device& device,
                                                                                bitoscope::plugin::Progress&) {
  auto opened = openWithLink(found);
  if (!opened.has_value()) return std::unexpected(opened.error());
  auto& [usb, link] = *opened;
  if (const auto serial = serialNumberOf(usb); !serial.empty()) device.setSerialNumber(serial);
  auto session = std::make_unique<WeactSession>(std::move(usb), link);
  const auto version = session->synchronize();
  if (!version.has_value()) {
    return std::unexpected(DeviceFailure{DeviceProblem::other,
                                         std::format("{} did not answer: {}", kDeviceName, version.error().text)});
  }
  bitoscope_log(BITOSCOPE_LOG_INFO, "%s firmware %u, bootloader %u, %s", kDeviceName,
                static_cast<unsigned>(version->application), static_cast<unsigned>(version->bootloader),
                link == Link::superSpeed ? "USB 3 SuperSpeed" : "USB 2.0 high speed");
  return session;
}

}

bitoscope::plugin::LogicAnalyzerInfo analyzerInfo(Link link) {
  LogicAnalyzerInfo info;
  info.numChannels = kNumChannels;
  info.sampleRatesMilliHz = ratesFor(link, SampleWidth::eightChannels);
  info.deviceBytes = DeviceBytes{Layout::sampleMajor, 0xFFFF, 2};
  const uint64_t eightChannelCeiling = ratesFor(link, SampleWidth::eightChannels).front();
  const uint64_t sixteenChannelCeiling = ratesFor(link, SampleWidth::sixteenChannels).front();
  if (eightChannelCeiling != sixteenChannelCeiling) {
    for (uint32_t channels = 1; channels <= kNumChannels; ++channels) {
      info.rateCeilingsMilliHz.push_back(channels <= 8 ? eightChannelCeiling : sixteenChannelCeiling);
    }
    info.rateCeilingReason = "more than 8 channels take 2 bytes a sample, and USB 2.0 carries about 40 MB/s";
  }
  info.properties.push_back({bitoscope::plugin::Property{
      kInputLevelId, "Input level",
      bitoscope::plugin::DecimalType{1, kMinInputLevelDecivolts, kMaxInputLevelDecivolts, kMaxInputLevelDecivolts},
      bitoscope::plugin::Unit::volt, false, "Logic level of signals under test; high/low threshold follows it"}});
  for (uint32_t channel = 0; channel < kNumChannels; ++channel) {
    info.channelPresets.push_back({channel, std::format("D{}", channel), {}});
  }
  return info;
}

std::vector<bitoscope::plugin::UsbId> usbIds() {
  return {{kVendorId, kProductId, kInterface, kDeviceName, kUsbManufacturer, kUsbProduct}};
}

bitoscope::plugin::DriverDescription driverDescription() {
  bitoscope::plugin::DriverDescription description;
  description.displayName = "WeAct Studio Logic Analyzer V2";
  description.version = "0.5.0";
  description.transport = bitoscope::plugin::Transport::usb;
  description.finder = bitoscope::plugin::usbFinder(usbIds());
  description.identify = identify;
  description.open = open;
  return description;
}

}
