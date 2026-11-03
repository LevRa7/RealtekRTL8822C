// SPDX-License-Identifier: BSD-3-Clause

#include "RTL8822CMgmtQueue.hpp"

#include <string.h>

RTL8822CMgmtQueue::RTL8822CMgmtQueue() : _host(0), _hardware(0) {}

void RTL8822CMgmtQueue::reset() {
    _host = 0;
    _hardware = 0;
}

uint32_t RTL8822CMgmtQueue::normalize(uint32_t registerValue) {
    // RTL8822C exposes the hardware read pointer in bits 16..27. The
    // register is wider than the 128-entry ring, so normalize before every
    // comparison exactly once at this boundary.
    return ((registerValue >> 16) & 0x0fffU) % kCapacity;
}

void RTL8822CMgmtQueue::observeHardware(uint32_t registerValue) {
    _hardware = normalize(registerValue);
}

bool RTL8822CMgmtQueue::empty() const {
    return _host == _hardware;
}

bool RTL8822CMgmtQueue::busy() const {
    return !empty();
}

bool RTL8822CMgmtQueue::canSubmit() const {
    return ((_host + 1U) % kCapacity) != _hardware;
}

bool RTL8822CMgmtQueue::nextSlot(uint32_t* slot) const {
    if (!slot || !canSubmit()) return false;
    *slot = _host;
    return true;
}

bool RTL8822CMgmtQueue::commit(uint32_t slot) {
    if (slot != _host || !canSubmit()) return false;
    _host = (_host + 1U) % kCapacity;
    return true;
}

uint32_t RTL8822CMgmtQueue::outstanding() const {
    return (_host + kCapacity - _hardware) % kCapacity;
}

static void writeLe32(uint8_t* destination, uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) destination[i] = static_cast<uint8_t>(value >> (8U * i));
}

bool RTL8822CMgmtQueue::buildDescriptor(
    uint8_t* payloadSlot, uint8_t* bufferDescriptor,
    const uint8_t* frame, uint32_t length, uint32_t iova, bool band5GHz,
    uint8_t reportSequence, bool requestReport) {
    if (!payloadSlot || !bufferDescriptor || !frame || length == 0 ||
        length > kMaxFrameSize || iova > UINT32_MAX - (kDescriptorSize + length - 1U))
        return false;

    // rtw88 tx.c: management uses DISQSELSEQ, fixed rate, no fallback and
    // EN_HWSEQ. Preserve the existing local 6 Mbps rate on both bands.
    memset(payloadSlot, 0, kDescriptorSize);
    writeLe32(payloadSlot, length | (kDescriptorSize << 16) | (1U << 26) | (1U << 31));
    writeLe32(payloadSlot + 4, (18U << 8) | ((band5GHz ? 7U : 8U) << 16));
    writeLe32(payloadSlot + 8, requestReport ? (1U << 19) : 0U);
    writeLe32(payloadSlot + 12, (1U << 8) | (1U << 10));
    writeLe32(payloadSlot + 16, 0x04U);
    writeLe32(payloadSlot + 24, reportSequence & 0xfcU);
    writeLe32(payloadSlot + 32, 1U << 15);
    uint16_t checksum = 0;
    for (uint32_t i = 0; i < kDescriptorSize; i += 2)
        checksum ^= static_cast<uint16_t>(payloadSlot[i] | (uint16_t(payloadSlot[i + 1]) << 8));
    writeLe32(payloadSlot + 28, checksum);
    memcpy(payloadSlot + kDescriptorSize, frame, length);

    // pci.c: two segments, descriptor followed by the 802.11 frame, and a
    // page count covering both. DMA synchronization precedes commit/doorbell.
    const uint32_t pages = (kDescriptorSize + length + 127U) / 128U;
    writeLe32(bufferDescriptor, kDescriptorSize | (pages << 16));
    writeLe32(bufferDescriptor + 4, iova);
    writeLe32(bufferDescriptor + 8, length);
    writeLe32(bufferDescriptor + 12, iova + kDescriptorSize);
    return true;
}
