// SPDX-License-Identifier: BSD-3-Clause

#include "RtwFirmwareProtocol.hpp"

#include <array>
#include <cassert>
#include <cstdint>

int main() {
    std::array<uint8_t, RtwFirmwareProtocol::kHeaderSize> header{};
    header[0x0c] = 0xe7;
    header[0x0d] = 0x01;
    header[0x0e] = 0x00;
    header[0x0f] = 0x00;

    assert(RtwFirmwareProtocol::featureWord(header.data(), header.size()) ==
           0x1e7U);
    assert(RtwFirmwareProtocol::hasScanNotifyFeature(header.data(), header.size()));
    assert(RtwFirmwareProtocol::scanNotifyCommand(true) == 0x159U);
    assert(RtwFirmwareProtocol::scanNotifyCommand(false) == 0x59U);
    const uint8_t scanResult[] = {RtwFirmwareProtocol::kC2hScanResult, 7, 0x2a};
    uint8_t density = 0;
    assert(RtwFirmwareProtocol::parseScanResult(scanResult, sizeof(scanResult),
                                                &density));
    assert(density == 0x2a);
    assert(!RtwFirmwareProtocol::parseScanResult(scanResult, 2, &density));
    const uint8_t otherC2h[] = {0x37, 0, 1};
    assert(!RtwFirmwareProtocol::parseScanResult(otherC2h, sizeof(otherC2h),
                                                 &density));
    std::array<uint8_t, 8> unaligned{};
    assert(RtwFirmwareProtocol::writeLe32(unaligned.data() + 1, 7, 0,
                                          0xa1b2c3d4U));
    assert(unaligned[1] == 0xd4 && unaligned[2] == 0xc3 &&
           unaligned[3] == 0xb2 && unaligned[4] == 0xa1);
    assert(!RtwFirmwareProtocol::writeLe32(unaligned.data(), 3, 0, 1));
    assert(!RtwFirmwareProtocol::writeLe32(nullptr, 4, 0, 1));

    header[0x0c] = 0x40;
    assert(!RtwFirmwareProtocol::hasScanNotifyFeature(header.data(), header.size()));
    assert(RtwFirmwareProtocol::readLe32(header.data(), 0x0f, 0x0c) == 0);
    assert(RtwFirmwareProtocol::readLe16(header.data(), header.size(), 0x3f) == 0);
    assert(RtwFirmwareProtocol::readLe32(nullptr, header.size(), 0) == 0);
    return 0;
}
