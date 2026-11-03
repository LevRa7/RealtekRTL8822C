// SPDX-License-Identifier: BSD-3-Clause
/* Copyright (c) 2026 RealtekRTL8822C contributors. */

#ifndef RTW_WPA_CAPABILITIES_HPP
#define RTW_WPA_CAPABILITIES_HPP

#include <stddef.h>
#include <stdint.h>

/*
 * Beacon capability parsing is deliberately independent of IOKit.  A BSS can
 * advertise legacy WPA and RSN at the same time; the RSN advertisement is the
 * only one eligible for this driver's WPA2-PSK/CCMP association.
 */
struct RtwWpaCapabilities {
    bool hasRsn;
    bool hasWpa;
    bool rsnValid;
    bool rsnPskCcmp;
    bool rsnGroupCcmp;
    bool rsnPmfRequired;
};

enum RtwBssSecurityMode : uint8_t {
    RtwBssSecurityOpen = 0,
    RtwBssSecurityWpa = 1,
    RtwBssSecurityWpa2 = 2,
    RtwBssSecurityUnsupported = 3
};

static inline bool rtwWpaSuite(const uint8_t* suite, uint8_t type) {
    return suite && suite[0] == 0x00 && suite[1] == 0x0f &&
           suite[2] == 0xac && suite[3] == type;
}

static inline bool rtwParseRsnCapabilities(const uint8_t* ie, size_t ieLen,
                                           RtwWpaCapabilities* out) {
    if (!out) return false;
    out->rsnValid = false;
    out->rsnPskCcmp = false;
    out->rsnGroupCcmp = false;
    out->rsnPmfRequired = false;
    if (!ie || ieLen < 2 || ie[0] != 48 ||
        static_cast<size_t>(ie[1]) + 2U != ieLen || ieLen > 255U)
        return false;
    const uint8_t* p = ie + 2;
    size_t left = ieLen - 2;
    if (left < 2 || p[0] != 1 || p[1] != 0) return false;
    p += 2; left -= 2;
    if (left < 4) return false;
    out->rsnGroupCcmp = rtwWpaSuite(p, 4);
    p += 4; left -= 4;
    if (left < 2) return false;
    uint16_t pairwiseCount = static_cast<uint16_t>(p[0] | (p[1] << 8));
    p += 2; left -= 2;
    if (pairwiseCount == 0 || static_cast<size_t>(pairwiseCount) > left / 4U)
        return false;
    for (uint16_t i = 0; i < pairwiseCount; i++)
        out->rsnPskCcmp = out->rsnPskCcmp || rtwWpaSuite(p + i * 4U, 4);
    p += static_cast<size_t>(pairwiseCount) * 4U;
    left -= static_cast<size_t>(pairwiseCount) * 4U;
    if (left < 2) return false;
    uint16_t akmCount = static_cast<uint16_t>(p[0] | (p[1] << 8));
    p += 2; left -= 2;
    if (akmCount == 0 || static_cast<size_t>(akmCount) > left / 4U)
        return false;
    bool psk = false;
    for (uint16_t i = 0; i < akmCount; i++)
        psk = psk || rtwWpaSuite(p + i * 4U, 2);
    p += static_cast<size_t>(akmCount) * 4U;
    left -= static_cast<size_t>(akmCount) * 4U;
    uint16_t capabilities = 0;
    if (left) {
        if (left < 2) return false;
        capabilities = static_cast<uint16_t>(p[0] | (p[1] << 8));
        p += 2; left -= 2;
    }
    if (left) {
        if (left < 2) return false;
        uint16_t pmkidCount = static_cast<uint16_t>(p[0] | (p[1] << 8));
        p += 2; left -= 2;
        if (static_cast<size_t>(pmkidCount) > left / 16U) return false;
        p += static_cast<size_t>(pmkidCount) * 16U;
        left -= static_cast<size_t>(pmkidCount) * 16U;
        // The only remaining field is the optional group management cipher.
        if (left != 0 && left != 4) return false;
    }
    out->rsnPskCcmp = out->rsnPskCcmp && psk;
    out->rsnPmfRequired = (capabilities & (1U << 6)) != 0;
    out->rsnValid = out->rsnPskCcmp && out->rsnGroupCcmp &&
                    !out->rsnPmfRequired;
    return true;
}

static inline RtwWpaCapabilities rtwChooseWpaCapabilities(
    const uint8_t* rsnIe, size_t rsnLen,
    const uint8_t* wpaIe, size_t wpaLen) {
    RtwWpaCapabilities result = {};
    result.hasRsn = rsnIe && rsnLen != 0;
    result.hasWpa = wpaIe && wpaLen != 0;
    if (result.hasRsn)
        (void)rtwParseRsnCapabilities(rsnIe, rsnLen, &result);
    return result;
}

static inline RtwBssSecurityMode rtwClassifyBssSecurity(
    bool privacy, bool hasRsn, bool hasWpa, const RtwWpaCapabilities& caps) {
    // Presence is separate from stored length: oversized/invalid IEs and
    // Privacy-only (e.g. WEP) advertisements must never become open networks.
    if (hasRsn)
        return caps.rsnValid ? RtwBssSecurityWpa2 : RtwBssSecurityUnsupported;
    return privacy || hasWpa ? RtwBssSecurityUnsupported : RtwBssSecurityOpen;
}

#endif
