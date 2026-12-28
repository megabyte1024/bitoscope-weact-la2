/*
 * SPDX-License-Identifier: MIT
 */

#ifndef ANALYZER_SESSION_H
#define ANALYZER_SESSION_H

#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include "bitoscope_driver_cpp.h"
#include "bitoscope_driver_usb_cpp.h"
#include "command_pipe.h"
#include "usb_command_pipe.h"
#include "weact_protocol.h"

namespace weact {

inline constexpr const char* kInputLevelId = "input_level";

class AnalyzerSession : public bitoscope::plugin::Session, public bitoscope::plugin::LogicAnalyzer {
 public:
  AnalyzerSession(bitoscope::plugin::UsbDevice usb, std::string deviceName)
      : usb_(std::move(usb)), pipe_(usb_), deviceName_(std::move(deviceName)) {}

  virtual std::expected<std::string, LinkError> connect() = 0;

  bitoscope::plugin::LogicAnalyzer* logicAnalyzer() override { return this; }
  std::expected<void, std::string> prepare(const bitoscope::plugin::Capture& capture,
                                           bitoscope::plugin::Sink& sink) override;
  std::expected<void, std::string> capture(const bitoscope::plugin::Capture& capture,
                                           bitoscope::plugin::Sink& sink) override;

 protected:
  virtual std::vector<uint64_t> rates(SampleWidth width) const = 0;
  virtual bool chooseRate(SampleWidth width, uint64_t sampleRateMilliHz) = 0;
  virtual std::expected<void, LinkError> configure(SampleWidth width, int64_t inputLevelDecivolts) = 0;
  virtual std::expected<void, LinkError> start(SampleWidth width) = 0;
  virtual std::expected<void, LinkError> stop() = 0;
  virtual std::string whyStopped(SampleWidth width) = 0;
  virtual bool sendsSamplesAfterStop() const = 0;

  bitoscope::plugin::UsbDevice& usb() { return usb_; }
  CommandPipe& pipe() { return pipe_; }

 private:
  bitoscope::plugin::UsbDevice usb_;
  UsbCommandPipe pipe_;
  std::string deviceName_;
  SampleWidth width_ = SampleWidth::eightChannels;
};

}

#endif
