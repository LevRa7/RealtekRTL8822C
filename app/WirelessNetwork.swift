// SPDX-License-Identifier: BSD-3-Clause

import Foundation

struct ScanSnapshot: Decodable {
    let version: UInt32
    let generation: UInt32
    let entries: [ScanSnapshotEntry]
}

struct ScanSnapshotEntry: Decodable {
    let bssid: String
    let ssidHex: String
    let hidden: Bool
    let security: UInt8
    let channel: Int
    let centerChannel: Int
    let bandwidth: Int
    let rssi: Int
    let flags: UInt8
    let ageMs: UInt32

    var ssid: String {
        var bytes: [UInt8] = []
        var index = ssidHex.startIndex
        while index < ssidHex.endIndex {
            let next = ssidHex.index(index, offsetBy: 2,
                                     limitedBy: ssidHex.endIndex) ??
                       ssidHex.endIndex
            guard next > index,
                  let byte = UInt8(ssidHex[index..<next], radix: 16) else {
                return ""
            }
            bytes.append(byte)
            index = next
        }
        return String(decoding: bytes, as: UTF8.self)
    }
}

struct WirelessNetwork: Equatable {
    let ssid: String
    let securityName: String
    let channel: Int
    let centerChannel: Int
    let bandwidth: Int
    let rssi: Int
    let bssid: String
    let hidden: Bool
    let ageMs: UInt32
    let flags: UInt8
    let snapshotVersion: UInt32

    var hasUnsupportedSecurity: Bool {
        securityName == "Unsupported security" || securityName == "WPA"
    }
    var isSecure: Bool { securityName != "Open" }
    var requiresDfs: Bool {
        (flags & (1 << 7)) != 0 || (channel >= 52 && channel <= 144)
    }
    var isChannelAvailable: Bool {
        if channel == 0 { return true }
        return (channel >= 1 && channel <= 11) ||
            [36, 40, 44, 48, 149, 153, 157, 161, 165].contains(channel)
    }
    var isConnectable: Bool {
        if hasUnsupportedSecurity || requiresDfs || !isChannelAvailable {
            return false
        }
        // v3's flag includes security policy. Older snapshots only described
        // the channel and may predate the flag entirely.
        return snapshotVersion < 3 || (flags & (1 << 6)) != 0
    }
    var displayName: String {
        if !hidden { return ssid }
        let suffix = bssid.split(separator: ":").suffix(2).joined(separator: ":")
        return suffix.isEmpty ? "Hidden Network" : "Hidden Network (\(suffix))"
    }
}

func buildWirelessNetworks(from snapshot: ScanSnapshot) -> [WirelessNetwork] {
    return snapshot.entries.map { entry in
        let securityName: String
        switch entry.security {
        case 0:
            securityName = (entry.flags & (1 << 1)) != 0 ?
                "Unsupported security" : "Open"
        case 1: securityName = "WPA"
        case 2: securityName = "WPA2"
        default: securityName = "Unsupported security"
        }
        return WirelessNetwork(
            ssid: entry.ssid,
            securityName: securityName,
            channel: entry.channel,
            centerChannel: entry.centerChannel,
            bandwidth: entry.bandwidth,
            rssi: entry.rssi,
            bssid: entry.bssid,
            hidden: entry.hidden,
            ageMs: entry.ageMs,
            flags: entry.flags,
            snapshotVersion: snapshot.version)
    }.sorted {
        if $0.rssi != $1.rssi { return $0.rssi > $1.rssi }
        let nameOrder = $0.displayName.localizedCaseInsensitiveCompare($1.displayName)
        if nameOrder != .orderedSame { return nameOrder == .orderedAscending }
        return $0.bssid < $1.bssid
    }
}
