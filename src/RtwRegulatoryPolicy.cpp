// SPDX-License-Identifier: BSD-3-Clause

#include "RtwRegulatoryPolicy.hpp"

namespace RtwRegulatoryPolicy {
namespace {

static const CountryProfile kCountryProfiles[] = {
    {{'C', 'A', '\0'}, PowerDomain::IndustryCanada,
     PowerDomain::IndustryCanada, DfsRegion::Fcc},
    {{'D', 'E', '\0'}, PowerDomain::Etsi, PowerDomain::Etsi,
     DfsRegion::Etsi},
    {{'F', 'R', '\0'}, PowerDomain::Etsi, PowerDomain::Etsi,
     DfsRegion::Etsi},
    {{'G', 'B', '\0'}, PowerDomain::UnitedKingdom,
     PowerDomain::UnitedKingdom, DfsRegion::Etsi},
    {{'J', 'P', '\0'}, PowerDomain::JapanMkk, PowerDomain::JapanMkk,
     DfsRegion::Japan},
    {{'R', 'U', '\0'}, PowerDomain::Etsi, PowerDomain::Etsi,
     DfsRegion::Unset},
    {{'U', 'S', '\0'}, PowerDomain::Fcc, PowerDomain::Fcc,
     DfsRegion::Fcc}
};

static bool isUpperAlpha2(const char* alpha2) {
    if (!alpha2 || alpha2[2] != '\0') return false;
    // Linux wireless-regdb uses 00 for the worldwide fallback. It is a
    // well-formed policy input, but this driver deliberately has no TX
    // profile for it and lookupCountry() therefore returns UnsupportedRegion.
    if (alpha2[0] == '0' && alpha2[1] == '0') return true;
    return alpha2[0] >= 'A' && alpha2[0] <= 'Z' &&
           alpha2[1] >= 'A' && alpha2[1] <= 'Z';
}

static Evaluation denied(LookupResult result, TxDisposition disposition) {
    return {result, ChannelClass::Unsupported, PowerDomain::Unknown,
            DfsRegion::Unset, disposition};
}

} // namespace

LookupResult lookupCountry(const char* alpha2, CountryProfile* profile) {
    if (profile) *profile = CountryProfile{};
    if (!isUpperAlpha2(alpha2)) return LookupResult::InvalidCode;

    for (const CountryProfile& candidate : kCountryProfiles) {
        if (candidate.alpha2[0] == alpha2[0] &&
            candidate.alpha2[1] == alpha2[1]) {
            if (profile) *profile = candidate;
            return LookupResult::Supported;
        }
    }
    return LookupResult::UnsupportedRegion;
}

ChannelClass classifyChannel(uint16_t channel) {
    if (channel >= 1 && channel <= 13) return ChannelClass::TwoGHz;

    switch (channel) {
        case 36: case 40: case 44: case 48:
        case 149: case 153: case 157: case 161: case 165:
            return ChannelClass::FiveGHzNonDfs;
        case 52: case 56: case 60: case 64:
        case 100: case 104: case 108: case 112:
        case 116: case 120: case 124: case 128:
        case 132: case 136: case 140: case 144:
            return ChannelClass::FiveGHzDfs;
        default:
            return ChannelClass::Unsupported;
    }
}

bool requiresDfs(uint16_t channel) {
    return classifyChannel(channel) == ChannelClass::FiveGHzDfs;
}

Evaluation evaluate(const char* alpha2, uint16_t channel) {
    CountryProfile profile = {};
    const LookupResult lookup = lookupCountry(alpha2, &profile);
    if (lookup != LookupResult::Supported) {
        return denied(lookup, TxDisposition::DeniedUnknownRegion);
    }

    const ChannelClass channelClass = classifyChannel(channel);
    if (channelClass == ChannelClass::Unsupported) {
        return {lookup, channelClass, PowerDomain::Unknown, profile.dfsRegion,
                TxDisposition::DeniedUnsupportedChannel};
    }

    const PowerDomain powerDomain = channelClass == ChannelClass::TwoGHz ?
        profile.powerDomain2GHz : profile.powerDomain5GHz;
    if (channelClass == ChannelClass::FiveGHzDfs || channel == 12 ||
        channel == 13 || (channelClass == ChannelClass::FiveGHzNonDfs &&
                          profile.dfsRegion == DfsRegion::Unset)) {
        return {lookup, channelClass, powerDomain, profile.dfsRegion,
                TxDisposition::ReceiveOnlyCurrentScope};
    }

    // Regional channel rules and a validated board/rate power profile are
    // separate inputs; this layer never authorizes transmission by itself.
    return {lookup, channelClass, powerDomain, profile.dfsRegion,
            TxDisposition::RequiresRegionalAndPowerValidation};
}

} // namespace RtwRegulatoryPolicy
