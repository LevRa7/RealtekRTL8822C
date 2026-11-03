// SPDX-License-Identifier: BSD-3-Clause
/* Copyright (c) 2026 RealtekRTL8822C contributors. */

#ifndef RTW_FIRMWARE_PROTOCOL_HPP
#define RTW_FIRMWARE_PROTOCOL_HPP

#include <stddef.h>
#include <stdint.h>

/*
 * The RTL8822C firmware header is the same packed little-endian layout used
 * by rtw88. Keep parsing byte-based: the embedded byte array has no alignment
 * contract, and the future frontend must not inherit unaligned loads.
 */
namespace RtwFirmwareProtocol {

static constexpr size_t kHeaderSize = 64;
static constexpr size_t kFeatureOffset = 0x0c;
static constexpr uint32_t kFeatureSignature = 1U << 0;
static constexpr uint32_t kFeatureNotifyScan = 1U << 6;

static constexpr uint32_t kH2cCommandScan = 0x59U;
static constexpr uint32_t kScanStartBit = 1U << 8;
static constexpr uint8_t kC2hScanResult = 0x38U;

inline uint16_t readLe16(const uint8_t* bytes, size_t length, size_t offset) {
    if (!bytes || offset > length || length - offset < 2) return 0;
    return static_cast<uint16_t>(bytes[offset]) |
           static_cast<uint16_t>(bytes[offset + 1] << 8);
}

inline uint32_t readLe32(const uint8_t* bytes, size_t length, size_t offset) {
    if (!bytes || offset > length || length - offset < 4) return 0;
    return static_cast<uint32_t>(bytes[offset]) |
           (static_cast<uint32_t>(bytes[offset + 1]) << 8) |
           (static_cast<uint32_t>(bytes[offset + 2]) << 16) |
           (static_cast<uint32_t>(bytes[offset + 3]) << 24);
}

inline bool writeLe32(uint8_t* bytes, size_t length, size_t offset,
                      uint32_t value) {
    if (!bytes || offset > length || length - offset < 4) return false;
    bytes[offset] = static_cast<uint8_t>(value);
    bytes[offset + 1] = static_cast<uint8_t>(value >> 8);
    bytes[offset + 2] = static_cast<uint8_t>(value >> 16);
    bytes[offset + 3] = static_cast<uint8_t>(value >> 24);
    return true;
}

inline uint32_t featureWord(const uint8_t* bytes, size_t length) {
    return readLe32(bytes, length, kFeatureOffset);
}

inline bool hasScanNotifyFeature(const uint8_t* bytes, size_t length) {
    const uint32_t feature = featureWord(bytes, length);
    return (feature & kFeatureSignature) != 0 &&
           (feature & kFeatureNotifyScan) != 0;
}

inline uint32_t scanNotifyCommand(bool start) {
    return kH2cCommandScan | (start ? kScanStartBit : 0U);
}

inline bool parseScanResult(const uint8_t* c2h, size_t length,
                            uint8_t* density) {
    // C2H header is id/sequence; Linux consumes payload[0] as density.
    if (!c2h || !density || length < 3 || c2h[0] != kC2hScanResult)
        return false;
    *density = c2h[2];
    return true;
}

} // namespace RtwFirmwareProtocol

#endif
