/*
 * SPDX-License-Identifier: MIT
 */

#include "weact_driver.h"

int main(int argc, char** argv) { return bitoscope::plugin::runDriver(argc, argv, weact::driverDescription()); }
