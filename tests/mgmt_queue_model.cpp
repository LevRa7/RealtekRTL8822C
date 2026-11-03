#include "RTL8822CMgmtQueue.hpp"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <array>

static uint32_t registerFor(uint32_t index) {
    return (index & 0x0fffU) << 16;
}

static uint32_t readLe32(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) |
           (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

static void descriptors() {
    using Q = RTL8822CMgmtQueue;
    std::array<uint8_t, Q::kPayloadSlotSize + 2> payload{};
    std::array<uint8_t, Q::kBufferDescriptorSize + 2> bd{};
    std::array<uint8_t, Q::kMaxFrameSize> frame{};
    frame.fill(0x5a);
    // Exercise unaligned destinations, both profiles/bands, and PCI page edges.
    const uint32_t lengths[] = {1, 26, 30, 33, 80, 81, 208, 209, 2000};
    for (bool band5 : {false, true}) for (bool report : {false, true}) {
        for (uint32_t length : lengths) {
            payload.fill(0xa5);
            bd.fill(0xa5);
            assert(Q::buildDescriptor(payload.data() + 1, bd.data() + 1,
                                     frame.data(), length, 0x12345000,
                                     band5, 0x88, report));
            const uint8_t* tx = payload.data() + 1;
            const uint8_t* buffer = bd.data() + 1;
            assert(readLe32(tx) == (0x84300000U | length));
            assert(readLe32(tx + 4) == (band5 ? 0x00071200U : 0x00081200U));
            assert(readLe32(tx + 8) == (report ? 0x00080000U : 0U));
            assert(readLe32(tx + 12) == 0x500U);
            assert(readLe32(tx + 16) == 4U);
            assert(readLe32(tx + 20) == 0U);
            assert(readLe32(tx + 24) == 0x88U);
            assert(readLe32(tx + 32) == 0x8000U);
            for (unsigned offset : {36U, 40U, 44U}) assert(readLe32(tx + offset) == 0U);
            uint16_t checksum = 0;
            for (unsigned i = 0; i < 48; i += 2)
                checksum ^= uint16_t(tx[i] | (uint16_t(tx[i + 1]) << 8));
            assert(checksum == 0U);
            assert(std::memcmp(tx + 48, frame.data(), length) == 0);
            assert((readLe32(buffer) & 0xffffU) == 48U);
            assert((readLe32(buffer) >> 16) == (length + 47U) / 128U + 1U);
            assert(readLe32(buffer + 4) == 0x12345000U);
            assert(readLe32(buffer + 8) == length);
            assert(readLe32(buffer + 12) == 0x12345030U);
            assert(payload.front() == 0xa5 && payload.back() == 0xa5);
            assert(bd.front() == 0xa5 && bd.back() == 0xa5);
            assert(payload[1 + 48 + length] == 0xa5);
        }
    }
    // Invalid input must not touch either DMA buffer.
    auto savedPayload = payload;
    auto savedBd = bd;
    assert(!Q::buildDescriptor(payload.data()+1, bd.data()+1, nullptr, 30, 0, false, 0, false));
    assert(!Q::buildDescriptor(payload.data()+1, bd.data()+1, frame.data(), 0, 0, false, 0, false));
    assert(!Q::buildDescriptor(payload.data()+1, bd.data()+1, frame.data(), 2001, 0, false, 0, false));
    assert(!Q::buildDescriptor(payload.data()+1, bd.data()+1, frame.data(), 30, 0xfffffff0, false, 0, false));
    assert(payload == savedPayload && bd == savedBd);
}

static void wraparound() {
    RTL8822CMgmtQueue queue;
    uint32_t sent = 0, completed = 0, slot = 0;
    // Many wraps with delayed and batched completions. Accepted descriptors
    // must never exceed the 127 device-owned slots or reuse one prematurely.
    for (unsigned cycle = 0; cycle < 10000; ++cycle) {
        if (cycle % 3 == 0 && completed < sent) {
            completed += (sent - completed > 7) ? 7 : sent - completed;
            queue.observeHardware(registerFor((completed % 128U) + 256U));
        }
        for (unsigned burst = 0; burst < 4; ++burst) {
            const uint32_t before = queue.hostIndex();
            if (sent - completed == 127) {
                assert(!queue.nextSlot(&slot));
                assert(queue.hostIndex() == before);
            } else {
                assert(queue.nextSlot(&slot));
                assert(slot == sent % 128U);
                assert(!queue.commit(128U));
                assert(queue.commit(slot));
                ++sent;
            }
        }
        assert(queue.outstanding() == sent - completed);
    }
    queue.observeHardware(registerFor(sent % 128U));
    assert(queue.empty());
    assert(!queue.nextSlot(nullptr));
}

int main() {
    descriptors();
    wraparound();
    using Result = RTL8822CMgmtQueue::SubmitResult;
    assert(RTL8822CMgmtQueue::retryable(Result::RingFull));
    assert(!RTL8822CMgmtQueue::retryable(Result::NotReady));
    assert(!RTL8822CMgmtQueue::retryable(Result::InvalidFrame));
    assert(!RTL8822CMgmtQueue::retryable(Result::Success));
    RTL8822CMgmtQueue queue;
    assert(queue.empty());
    assert(queue.canSubmit());
    assert(queue.outstanding() == 0U);
    assert(RTL8822CMgmtQueue::normalize(0x0abc0000U) == 60U);

    uint32_t slot = 99;
    assert(queue.nextSlot(&slot) && slot == 0U);
    assert(queue.commit(slot));
    assert(queue.hostIndex() == 1U);
    assert(queue.busy());
    assert(queue.outstanding() == 1U);

    queue.observeHardware(registerFor(1U));
    assert(queue.empty());
    assert(queue.outstanding() == 0U);

    // The last slot is deliberately reserved so a host pointer cannot become
    // indistinguishable from a hardware pointer after wraparound.
    for (uint32_t i = 1; i < RTL8822CMgmtQueue::kCapacity; ++i) {
        assert(queue.nextSlot(&slot));
        assert(slot == queue.hostIndex());
        assert(queue.commit(slot));
    }
    assert(queue.hostIndex() == 0U);
    assert(!queue.canSubmit());
    assert(!queue.nextSlot(&slot));
    assert(queue.outstanding() == RTL8822CMgmtQueue::kCapacity - 1U);
    assert(!queue.commit(0U));

    queue.observeHardware(registerFor(17U));
    assert(queue.canSubmit());
    assert(queue.outstanding() == RTL8822CMgmtQueue::kCapacity - 17U);

    queue.reset();
    assert(queue.empty());
    assert(queue.hostIndex() == 0U && queue.hardwareIndex() == 0U);
    return 0;
}
