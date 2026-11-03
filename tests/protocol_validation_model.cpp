// SPDX-License-Identifier: BSD-3-Clause
/* Copyright (c) 2026 RealtekRTL8822C contributors. */

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <vector>
#include "RtwWpaCapabilities.hpp"
#include "RTL8822CUserClientShared.h"

static_assert(static_cast<int>(RtwBssSecurityOpen) == kRTL8822CScanSecurityOpen &&
              static_cast<int>(RtwBssSecurityWpa) == kRTL8822CScanSecurityWpa &&
              static_cast<int>(RtwBssSecurityWpa2) == kRTL8822CScanSecurityWpa2 &&
              static_cast<int>(RtwBssSecurityUnsupported) ==
                  kRTL8822CScanSecurityUnsupported,
              "BSS parser and snapshot security values must agree");

static uint16_t readBe16(const uint8_t* value) {
    return static_cast<uint16_t>((static_cast<uint16_t>(value[0]) << 8) |
                                 value[1]);
}

static bool acceptsWpa2PskCcmp(const std::vector<uint8_t>& ie) {
    RtwWpaCapabilities caps = {};
    return rtwParseRsnCapabilities(ie.data(), ie.size(), &caps) && caps.rsnValid;
}

enum class EapolKind { Invalid, Message1, Message3, GroupMessage1 };

static EapolKind classifyEapol(const std::vector<uint8_t>& eapol) {
    if (eapol.size() < 99 || eapol[1] != 3 || eapol[4] != 2)
        return EapolKind::Invalid;
    size_t total = 4U + readBe16(eapol.data() + 2);
    if (total < 99 || total > eapol.size() ||
        99U + readBe16(eapol.data() + 97) > total)
        return EapolKind::Invalid;
    uint16_t keyInfo = readBe16(eapol.data() + 5);
    if ((keyInfo & 7) != 2 ||
        (keyInfo & ((1U << 10) | (1U << 11) | (1U << 13))))
        return EapolKind::Invalid;
    bool pairwise = (keyInfo & (1U << 3)) != 0;
    bool mic = (keyInfo & (1U << 8)) != 0;
    bool ack = (keyInfo & (1U << 7)) != 0;
    if (pairwise && ack && !mic) return EapolKind::Message1;
    if (pairwise && ack && mic) return EapolKind::Message3;
    if (!pairwise && ack && mic) return EapolKind::GroupMessage1;
    return EapolKind::Invalid;
}

static bool acceptPn(uint64_t& lastPn, uint64_t pn) {
    if (pn == 0 || pn <= lastPn) return false;
    lastPn = pn;
    return true;
}

static std::vector<uint8_t> validRsn() {
    return {48, 20, 1, 0,
            0x00,0x0f,0xac,0x04,
            1,0, 0x00,0x0f,0xac,0x04,
            1,0, 0x00,0x0f,0xac,0x02,
            0,0};
}

static void testRsnCapabilities() {
    std::vector<uint8_t> rsn = validRsn();
    assert(acceptsWpa2PskCcmp(rsn));
    rsn.resize(20); // RSN capabilities are optional.
    rsn[1] = 18;
    assert(acceptsWpa2PskCcmp(rsn));

    for (size_t length = 0; length < 20; length++) {
        rsn = validRsn();
        rsn.resize(length);
        if (length >= 2) rsn[1] = static_cast<uint8_t>(length - 2);
        assert(!acceptsWpa2PskCcmp(rsn));
    }
    for (size_t index : {size_t(7), size_t(13), size_t(19)}) {
        rsn = validRsn();
        rsn[index] = index == 19 ? 1 : 2; // Enterprise, group/pairwise TKIP.
        RtwWpaCapabilities caps = {};
        assert(rtwParseRsnCapabilities(rsn.data(), rsn.size(), &caps));
        assert(!caps.rsnValid);
        assert(rtwClassifyBssSecurity(true, true, false, caps) ==
               RtwBssSecurityUnsupported);
    }
    rsn = validRsn();
    rsn[8] = 0; // Empty pairwise list.
    assert(!acceptsWpa2PskCcmp(rsn));
    rsn = validRsn();
    rsn[14] = 0xff; // Oversized AKM list.
    assert(!acceptsWpa2PskCcmp(rsn));
    rsn = validRsn();
    rsn[20] = 0x80; // PMF capable without requiring it.
    assert(acceptsWpa2PskCcmp(rsn));
    rsn[20] |= 0x40;
    assert(!acceptsWpa2PskCcmp(rsn));
    rsn = validRsn();
    rsn[14] = 2; // PSK + SAE transition mode, PMF optional.
    rsn.insert(rsn.begin() + 20, {0x00, 0x0f, 0xac, 0x08});
    rsn[1] = static_cast<uint8_t>(rsn.size() - 2);
    assert(acceptsWpa2PskCcmp(rsn));

    // Exercise every optional-tail boundary with consistent outer IE lengths.
    rsn = validRsn();
    rsn.insert(rsn.end(), {1, 0}); // One PMKID.
    rsn.resize(rsn.size() + 16, 0);
    rsn.insert(rsn.end(), {0x00, 0x0f, 0xac, 0x06});
    const std::vector<uint8_t> full = rsn;
    for (size_t length = 20; length <= full.size(); length++) {
        rsn.assign(full.begin(), full.begin() + length);
        rsn[1] = static_cast<uint8_t>(length - 2);
        assert(acceptsWpa2PskCcmp(rsn) ==
               (length == 20 || length == 22 || length == 40 || length == 44));
    }
    rsn = validRsn();
    rsn.insert(rsn.end(), {0, 0, 0x00, 0x0f, 0xac, 0x06});
    rsn[1] = static_cast<uint8_t>(rsn.size() - 2);
    assert(acceptsWpa2PskCcmp(rsn));
    rsn.push_back(0); // No defined field after group management cipher.
    rsn[1]++;
    assert(!acceptsWpa2PskCcmp(rsn));

    RtwWpaCapabilities caps = {};
    rsn = validRsn();
    assert(rtwParseRsnCapabilities(rsn.data(), rsn.size(), &caps));
    assert(caps.rsnValid);
    assert(!rtwParseRsnCapabilities(nullptr, 0, &caps));
    assert(!caps.rsnValid && !caps.rsnPskCcmp && !caps.rsnGroupCcmp);
    assert(!rtwParseRsnCapabilities(rsn.data(), rsn.size(), nullptr));
    assert(rtwClassifyBssSecurity(false, false, false, caps) == RtwBssSecurityOpen);
    assert(rtwClassifyBssSecurity(true, false, false, caps) == RtwBssSecurityUnsupported);
    assert(rtwClassifyBssSecurity(false, false, true, caps) == RtwBssSecurityUnsupported);
    // An oversized IE is present but cannot be stored by the BSS cache.
    assert(rtwClassifyBssSecurity(false, true, false, caps) == RtwBssSecurityUnsupported);
}

static std::vector<uint8_t> eapolWith(uint16_t keyInfo) {
    std::vector<uint8_t> frame(99, 0);
    frame[0] = 2;
    frame[1] = 3;
    frame[2] = 0;
    frame[3] = 95;
    frame[4] = 2;
    frame[5] = static_cast<uint8_t>(keyInfo >> 8);
    frame[6] = static_cast<uint8_t>(keyInfo);
    return frame;
}

int main() {
    testRsnCapabilities();
    std::vector<uint8_t> rsn = validRsn();
    assert(acceptsWpa2PskCcmp(rsn));
    rsn.pop_back();
    assert(!acceptsWpa2PskCcmp(rsn));
    rsn = validRsn();
    rsn[8] = 2; // Claims two pairwise suites but carries only one.
    assert(!acceptsWpa2PskCcmp(rsn));
    rsn = validRsn();
    rsn[19] = 8; // SAE instead of PSK.
    assert(!acceptsWpa2PskCcmp(rsn));
    rsn = validRsn();
    rsn[20] = 0x40; // Management-frame protection required.
    assert(!acceptsWpa2PskCcmp(rsn));

    const uint16_t descriptorV2 = 2;
    assert(classifyEapol(eapolWith(descriptorV2 | (1U << 3) | (1U << 7))) ==
           EapolKind::Message1);
    assert(classifyEapol(eapolWith(descriptorV2 | (1U << 3) | (1U << 7) |
                                          (1U << 8))) == EapolKind::Message3);
    assert(classifyEapol(eapolWith(descriptorV2 | (1U << 7) | (1U << 8))) ==
           EapolKind::GroupMessage1);
    std::vector<uint8_t> truncated(98, 0);
    assert(classifyEapol(truncated) == EapolKind::Invalid);
    std::vector<uint8_t> oversized = eapolWith(descriptorV2 | (1U << 3) |
                                               (1U << 7));
    oversized[97] = 0;
    oversized[98] = 1;
    assert(classifyEapol(oversized) == EapolKind::Invalid);
    assert(classifyEapol(eapolWith(descriptorV2 | (1U << 3) | (1U << 7) |
                                          (1U << 10))) == EapolKind::Invalid);

    uint64_t lastPn = 0;
    assert(!acceptPn(lastPn, 0));
    assert(acceptPn(lastPn, 1));
    assert(!acceptPn(lastPn, 1));
    assert(!acceptPn(lastPn, 0));
    assert(acceptPn(lastPn, 2));

    std::vector<uint8_t> mixed = validRsn();
    const uint8_t wpa[] = {221, 22, 0x00,0x50,0xf2,0x01, 1,0,
                           0x00,0x50,0xf2,0x02, 1,0,
                           0x00,0x50,0xf2,0x02, 1,0,
                           0x00,0x50,0xf2,0x02};
    RtwWpaCapabilities mixedCaps = rtwChooseWpaCapabilities(
        mixed.data(), mixed.size(), wpa, sizeof(wpa));
    assert(mixedCaps.hasRsn && mixedCaps.hasWpa && mixedCaps.rsnValid);
    assert(rtwClassifyBssSecurity(true, true, true, mixedCaps) == RtwBssSecurityWpa2);
    mixed[19] = 8; // SAE is present as the only AKM.
    mixedCaps = rtwChooseWpaCapabilities(mixed.data(), mixed.size(),
                                         wpa, sizeof(wpa));
    assert(mixedCaps.hasRsn && mixedCaps.hasWpa && !mixedCaps.rsnValid);
    assert(!rtwParseRsnCapabilities(mixed.data(), mixed.size() - 1,
                                     &mixedCaps));
    return 0;
}
