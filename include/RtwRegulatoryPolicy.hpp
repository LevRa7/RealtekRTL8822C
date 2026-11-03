// SPDX-License-Identifier: BSD-3-Clause
/* Copyright (c) 2026 RealtekRTL8822C contributors. */

#ifndef RTW_REGULATORY_POLICY_HPP
#define RTW_REGULATORY_POLICY_HPP

#include <stdint.h>

namespace RtwRegulatoryPolicy {

enum class PowerDomain : uint8_t {
    Unknown,
    Fcc,
    IndustryCanada,
    Etsi,
    UnitedKingdom,
    JapanMkk
};

enum class DfsRegion : uint8_t {
    Unset,
    Fcc,
    Etsi,
    Japan
};

struct CountryProfile {
    char alpha2[3];
    PowerDomain powerDomain2GHz;
    PowerDomain powerDomain5GHz;
    DfsRegion dfsRegion;
};

enum class LookupResult : uint8_t {
    Supported,
    InvalidCode,
    UnsupportedRegion
};

enum class ChannelClass : uint8_t {
    Unsupported,
    TwoGHz,
    FiveGHzNonDfs,
    FiveGHzDfs
};

enum class TxDisposition : uint8_t {
    DeniedUnknownRegion,
    DeniedUnsupportedChannel,
    ReceiveOnlyCurrentScope,
    RequiresRegionalAndPowerValidation
};

struct Evaluation {
    LookupResult regionResult;
    ChannelClass channelClass;
    PowerDomain powerDomain;
    DfsRegion dfsRegion;
    TxDisposition disposition;
};

LookupResult lookupCountry(const char* alpha2, CountryProfile* profile);
ChannelClass classifyChannel(uint16_t channel);
bool requiresDfs(uint16_t channel);
Evaluation evaluate(const char* alpha2, uint16_t channel);

} // namespace RtwRegulatoryPolicy

#endif
