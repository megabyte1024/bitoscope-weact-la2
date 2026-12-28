/*
 * SPDX-License-Identifier: MIT
 */

#include "weact_driver.h"

#include <array>
#include <format>
#include <memory>
#include <string>

#include "open_firmware_protocol.h"
#include "open_firmware_session.h"
#include "weact_session.h"

namespace weact {

namespace {

using bitoscope::plugin::Device;
using bitoscope::plugin::DeviceBytes;
using bitoscope::plugin::DeviceFailure;
using bitoscope::plugin::DeviceProblem;
using bitoscope::plugin::FoundDevice;
using bitoscope::plugin::Layout;
using bitoscope::plugin::LogicAnalyzerInfo;
using bitoscope::plugin::LogLevel;
using bitoscope::plugin::UsbDevice;
using bitoscope::plugin::UsbSpeed;
using bitoscope::plugin::UsbString;

constexpr uint16_t kVendorId = 0x1A86;
constexpr uint16_t kProductId = 0x5537;
constexpr uint8_t kInterface = 0;
constexpr uint32_t kNumChannels = 16;

struct FirmwareNames {
  Firmware firmware;
  const char* deviceName;
  const char* usbManufacturer;
  const char* usbProduct;
};

constexpr std::array kFirmwareNames{
    FirmwareNames{Firmware::weact, "WeAct Studio Logic Analyzer V2", "WeAct Studio", "Logic Analyzer V2"},
    FirmwareNames{Firmware::open, "WeAct Studio Logic Analyzer V2 (open firmware)", "bitoscope", "LA2 own firmware"},
};

const char* deviceNameOf(Firmware firmware) {
  return firmware == Firmware::open ? kFirmwareNames[1].deviceName : kFirmwareNames[0].deviceName;
}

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

struct UsbStrings {
  std::string manufacturer;
  std::string product;
  std::string serialNumber;
};

std::expected<UsbStrings, std::string> usbStringsOf(UsbDevice& usb) {
  const auto manufacturer = usb.string(UsbString::manufacturer);
  if (!manufacturer.has_value()) return std::unexpected(manufacturer.error().text);
  const auto product = usb.string(UsbString::product);
  if (!product.has_value()) return std::unexpected(product.error().text);
  return UsbStrings{*manufacturer, *product, usb.string(UsbString::serialNumber).value_or("")};
}

struct OpenedAnalyzer {
  UsbDevice usb;
  Firmware firmware;
  Link link;
  std::string serialNumber;
};

std::expected<OpenedAnalyzer, DeviceFailure> openAnalyzer(const FoundDevice& found) {
  auto usb = UsbDevice::open(found);
  if (!usb.has_value()) return std::unexpected(usb.error());
  const auto strings = usbStringsOf(*usb);
  if (!strings.has_value()) {
    return std::unexpected(
        DeviceFailure{DeviceProblem::other, std::format("USB names could not be read: {}", strings.error())});
  }
  const auto firmware = firmwareOf(strings->manufacturer, strings->product);
  if (!firmware.has_value()) {
    return std::unexpected(DeviceFailure{
        DeviceProblem::notSupported,
        std::format("firmware is not known: USB names '{}', '{}'", strings->manufacturer, strings->product)});
  }
  const auto link = linkOf(usb->speed());
  if (!link.has_value()) {
    return std::unexpected(DeviceFailure{
        DeviceProblem::notSupported, std::format("{} needs USB 2.0 high speed or faster", deviceNameOf(*firmware))});
  }
  const bool serialIsUnique = *firmware == Firmware::weact;
  return OpenedAnalyzer{std::move(*usb), *firmware, *link, serialIsUnique ? strings->serialNumber : std::string{}};
}

std::unique_ptr<AnalyzerSession> sessionFor(OpenedAnalyzer opened) {
  const char* name = deviceNameOf(opened.firmware);
  if (opened.firmware == Firmware::open) {
    return std::make_unique<OpenFirmwareSession>(std::move(opened.usb), name, opened.link);
  }
  return std::make_unique<WeactSession>(std::move(opened.usb), name, opened.link);
}

std::expected<void, DeviceFailure> identify(const FoundDevice& found, Device& device) {
  const auto opened = openAnalyzer(found);
  if (!opened.has_value()) return std::unexpected(opened.error());
  device.setName(deviceNameOf(opened->firmware));
  if (!opened->serialNumber.empty()) device.setSerialNumber(opened->serialNumber);
  const auto info = opened->firmware == Firmware::open ? openFirmwareAnalyzerInfo(opened->link) : analyzerInfo(opened->link);
  if (auto added = device.add(info); !added.has_value()) {
    return std::unexpected(DeviceFailure{DeviceProblem::other, added.error()});
  }
  return {};
}

std::expected<std::unique_ptr<bitoscope::plugin::Session>, DeviceFailure> open(const FoundDevice& found,
                                                                                Device& device,
                                                                                bitoscope::plugin::Progress&) {
  auto opened = openAnalyzer(found);
  if (!opened.has_value()) return std::unexpected(opened.error());
  if (!opened->serialNumber.empty()) device.setSerialNumber(opened->serialNumber);
  const char* name = deviceNameOf(opened->firmware);
  auto session = sessionFor(std::move(*opened));
  const auto connected = session->connect();
  if (!connected.has_value()) {
    return std::unexpected(
        DeviceFailure{DeviceProblem::other, std::format("{} did not answer: {}", name, connected.error().text)});
  }
  bitoscope::plugin::log(LogLevel::info, "{}: {}", name, *connected);
  return session;
}

constexpr const char* kUsb2CeilingReason = "more than 8 channels take 2 bytes a sample, and USB 2.0 carries about 40 MB/s";

LogicAnalyzerInfo infoWith(const std::vector<uint64_t>& eightChannelRates,
                           const std::vector<uint64_t>& sixteenChannelRates, const char* ceilingReason) {
  LogicAnalyzerInfo info;
  info.numChannels = kNumChannels;
  info.sampleRatesMilliHz = eightChannelRates;
  info.deviceBytes = DeviceBytes{Layout::sampleMajor, 0xFFFF, 2};
  if (eightChannelRates.front() != sixteenChannelRates.front()) {
    for (uint32_t channels = 1; channels <= kNumChannels; ++channels) {
      info.rateCeilingsMilliHz.push_back(channels <= 8 ? eightChannelRates.front() : sixteenChannelRates.front());
    }
    info.rateCeilingReason = ceilingReason;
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

}

std::optional<Firmware> firmwareOf(std::string_view usbManufacturer, std::string_view usbProduct) {
  for (const FirmwareNames& names : kFirmwareNames) {
    if (usbManufacturer == names.usbManufacturer && usbProduct == names.usbProduct) return names.firmware;
  }
  return std::nullopt;
}

LogicAnalyzerInfo analyzerInfo(Link link) {
  return infoWith(ratesFor(link, SampleWidth::eightChannels), ratesFor(link, SampleWidth::sixteenChannels),
                  kUsb2CeilingReason);
}

LogicAnalyzerInfo openFirmwareAnalyzerInfo(Link link) {
  return infoWith(open_firmware::ratesFor(link, SampleWidth::eightChannels),
                  open_firmware::ratesFor(link, SampleWidth::sixteenChannels),
                  link == Link::highSpeed ? kUsb2CeilingReason
                                          : "more than 8 channels take 2 bytes a sample, and USB 3 carries about 417 MB/s");
}

std::vector<bitoscope::plugin::UsbId> usbIds() {
  std::vector<bitoscope::plugin::UsbId> ids;
  for (const FirmwareNames& names : kFirmwareNames) {
    ids.push_back({kVendorId, kProductId, kInterface, names.deviceName, names.usbManufacturer, names.usbProduct});
  }
  return ids;
}

bitoscope::plugin::DriverDescription driverDescription() {
  bitoscope::plugin::DriverDescription description;
  description.displayName = deviceNameOf(Firmware::weact);
  description.version = "0.6.0";
  description.transport = bitoscope::plugin::Transport::usb;
  description.finder = bitoscope::plugin::usbFinder(usbIds());
  description.identify = identify;
  description.open = open;
  return description;
}

}
