/*
 * SPDX-License-Identifier: MIT
 */

#ifndef WEACT_SESSION_H
#define WEACT_SESSION_H

#include "analyzer_session.h"
#include "weact_command_link.h"

namespace weact {

class WeactSession final : public AnalyzerSession {
 public:
  WeactSession(bitoscope::plugin::UsbDevice usb, std::string deviceName, Link link)
      : AnalyzerSession(std::move(usb), std::move(deviceName)), link_(link), commands_(pipe()) {}

  std::expected<std::string, LinkError> connect() override;

 protected:
  std::vector<uint64_t> rates(SampleWidth width) const override { return ratesFor(link_, width); }
  bool chooseRate(SampleWidth width, uint64_t sampleRateMilliHz) override;
  std::expected<void, LinkError> configure(SampleWidth width, int64_t inputLevelDecivolts) override;
  std::expected<void, LinkError> start(SampleWidth width) override;
  std::expected<void, LinkError> stop() override;
  std::string whyStopped(SampleWidth width) override;
  bool sendsSamplesAfterStop() const override { return true; }

 private:
  Link link_;
  CommandLink commands_;
  uint8_t rateCode_ = 0;
};

}

#endif
