// SPDX-License-Identifier: BSD-3-Clause
/* Copyright (c) 2026 RealtekRTL8822C contributors. */

#ifndef RTL8822C_MGMT_QUEUE_HPP
#define RTL8822C_MGMT_QUEUE_HPP

#include <stdint.h>

/*
 * Transport-neutral MGMTQ ownership.
 *
 * The hardware adapter remains responsible for DMA memory, synchronization
 * and the doorbell. This object owns ring accounting and descriptor encoding.
 * The caller must serialize observe/nextSlot/build/commit/doorbell as one
 * transaction, including any live reset. Initialization/teardown resets require
 * quiesced producers and interrupts. No slot or buffer may outlive that lock.
 */
class RTL8822CMgmtQueue final {
public:
    enum : uint32_t {
        kCapacity = 128,
        kBufferDescriptorSize = 16,
        kDescriptorSize = 48,
        kPayloadSlotSize = 2048,
        kMaxFrameSize = kPayloadSlotSize - kDescriptorSize
    };
    enum class SubmitResult : uint8_t { Success, RingFull, InvalidFrame, NotReady };

    RTL8822CMgmtQueue();

    void reset();
    void observeHardware(uint32_t registerValue);

    bool empty() const;
    bool busy() const;
    bool canSubmit() const;
    bool nextSlot(uint32_t* slot) const;
    bool commit(uint32_t slot);

    uint32_t hostIndex() const { return _host; }
    uint32_t hardwareIndex() const { return _hardware; }
    uint32_t outstanding() const;

    static uint32_t normalize(uint32_t registerValue);
    static bool retryable(SubmitResult result) { return result == SubmitResult::RingFull; }

    // Buffers must cover kPayloadSlotSize/kBufferDescriptorSize bytes. The
    // IOVA is the mapped address of the payload slot, never a physical lookup.
    // The established management rate is 6 Mbps with B_20M/G rate IDs.
    static bool buildDescriptor(uint8_t* payloadSlot, uint8_t* bufferDescriptor,
                                const uint8_t* frame, uint32_t length,
                                uint32_t iova, bool band5GHz,
                                uint8_t reportSequence, bool requestReport);

private:
    uint32_t _host;
    uint32_t _hardware;
};

#endif
