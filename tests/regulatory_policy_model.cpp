#include <cassert>
#include <cstdint>
#include <initializer_list>

#include "RtwRegulatoryPolicy.hpp"

using namespace RtwRegulatoryPolicy;

int main() {
    CountryProfile profile = {};
    assert(lookupCountry("US", &profile) == LookupResult::Supported);
    assert(profile.powerDomain2GHz == PowerDomain::Fcc);
    assert(profile.powerDomain5GHz == PowerDomain::Fcc);
    assert(profile.dfsRegion == DfsRegion::Fcc);

    assert(lookupCountry("CA", &profile) == LookupResult::Supported);
    assert(profile.powerDomain5GHz == PowerDomain::IndustryCanada);
    assert(profile.dfsRegion == DfsRegion::Fcc);
    assert(lookupCountry("DE", &profile) == LookupResult::Supported);
    assert(profile.powerDomain5GHz == PowerDomain::Etsi);
    assert(profile.dfsRegion == DfsRegion::Etsi);
    assert(lookupCountry("JP", &profile) == LookupResult::Supported);
    assert(profile.powerDomain5GHz == PowerDomain::JapanMkk);
    assert(profile.dfsRegion == DfsRegion::Japan);

    assert(lookupCountry("RU", &profile) == LookupResult::Supported);
    assert(profile.powerDomain5GHz == PowerDomain::Etsi);
    assert(profile.dfsRegion == DfsRegion::Unset);
    assert(lookupCountry("00", &profile) == LookupResult::UnsupportedRegion);
    assert(profile.powerDomain5GHz == PowerDomain::Unknown);
    assert(lookupCountry("ZZ", &profile) == LookupResult::UnsupportedRegion);
    assert(lookupCountry("us", &profile) == LookupResult::InvalidCode);
    assert(lookupCountry("USA", &profile) == LookupResult::InvalidCode);
    assert(lookupCountry(nullptr, &profile) == LookupResult::InvalidCode);

    for (uint16_t channel : {1, 6, 11, 12, 13})
        assert(classifyChannel(channel) == ChannelClass::TwoGHz);
    assert(classifyChannel(14) == ChannelClass::Unsupported);
    for (uint16_t channel : {36, 40, 44, 48, 149, 153, 157, 161, 165})
        assert(classifyChannel(channel) == ChannelClass::FiveGHzNonDfs);
    for (uint16_t channel : {52, 56, 60, 64, 100, 104, 108, 112,
                             116, 120, 124, 128, 132, 136, 140, 144}) {
        assert(classifyChannel(channel) == ChannelClass::FiveGHzDfs);
        assert(requiresDfs(channel));
    }
    for (uint16_t channel : {0, 49, 68, 96, 145, 148, 166, 177}) {
        assert(classifyChannel(channel) == ChannelClass::Unsupported);
        assert(!requiresDfs(channel));
    }

    Evaluation decision = evaluate("US", 36);
    assert(decision.regionResult == LookupResult::Supported);
    assert(decision.powerDomain == PowerDomain::Fcc);
    assert(decision.disposition ==
           TxDisposition::RequiresRegionalAndPowerValidation);

    decision = evaluate("US", 52);
    assert(decision.channelClass == ChannelClass::FiveGHzDfs);
    assert(decision.disposition == TxDisposition::ReceiveOnlyCurrentScope);

    decision = evaluate("RU", 100);
    assert(decision.dfsRegion == DfsRegion::Unset);
    assert(decision.disposition == TxDisposition::ReceiveOnlyCurrentScope);

    decision = evaluate("RU", 1);
    assert(decision.powerDomain == PowerDomain::Etsi);
    assert(decision.disposition ==
           TxDisposition::RequiresRegionalAndPowerValidation);

    decision = evaluate("00", 36);
    assert(decision.regionResult == LookupResult::UnsupportedRegion);
    assert(decision.powerDomain == PowerDomain::Unknown);
    assert(decision.disposition == TxDisposition::DeniedUnknownRegion);

    decision = evaluate("US", 68);
    assert(decision.disposition == TxDisposition::DeniedUnsupportedChannel);
    return 0;
}
