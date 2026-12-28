/*
 * SPDX-License-Identifier: MIT
 */

#ifndef OPEN_FIRMWARE_SESSION_H
#define OPEN_FIRMWARE_SESSION_H

#include "analyzer_session.h"
#include "open_firmware_link.h"

namespace weact {

class OpenFirmwareSession final : public AnalyzerSession {
 public:
  OpenFirmwareSession(bitoscope::plugin::UsbDevice usb, std::string deviceName, Link link)
      : AnalyzerSession(std::move(usb), std::move(deviceName)), link_(link), commands_(pipe()) {}

  std::expected<std::string, LinkError> connect() override;

 protected:
  std::vector<uint64_t> rates(SampleWidth width) const override { return open_firmware::ratesFor(link_, width); }
  bool chooseRate(SampleWidth width, uint64_t sampleRateMilliHz) override;
  std::expected<void, LinkError> configure(SampleWidth width, int64_t inputLevelDecivolts) override;
  std::expected<void, LinkError> start(SampleWidth width) override;
  std::expected<void, LinkError> stop() override;
  std::string whyStopped(SampleWidth width) override;
  bool sendsSamplesAfterStop() const override { return false; }

 private:
  Link link_;
  open_firmware::FirmwareLink commands_;
  open_firmware::RateSetting setting_;
};

}

#endif
