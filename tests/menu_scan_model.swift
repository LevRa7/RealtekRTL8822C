// SPDX-License-Identifier: BSD-3-Clause

import Foundation

@main
struct MenuScanModelTest {
    static func main() throws {
        precondition(CommandLine.arguments.count == 2)
        let fixture = Process()
        fixture.executableURL = URL(fileURLWithPath: CommandLine.arguments[1])
        let pipe = Pipe()
        fixture.standardOutput = pipe
        try fixture.run()
        let data = pipe.fileHandleForReading.readDataToEndOfFile()
        fixture.waitUntilExit()
        precondition(fixture.terminationStatus == 0)
        let snapshots = try data.split(separator: 10).map {
            try JSONDecoder().decode(ScanSnapshot.self, from: Data($0))
        }
        precondition(snapshots.count == 3)
        precondition(snapshots[0].version == 2 && snapshots[1].version == 3)
        for snapshot in snapshots.prefix(2) {
            precondition(snapshot.generation == 42)
            let networks = buildWirelessNetworks(from: snapshot)
            precondition(networks.count == 13)
            func network(_ ssid: String) -> WirelessNetwork {
                return networks.first { $0.ssid == ssid }!
            }
            precondition(!network("Open").isSecure && network("Open").isConnectable)
            precondition(network("WPA2").isSecure && network("WPA2").isConnectable)
            precondition(network("WPA2").securityName == "WPA2")
            for name in ["Unsupported RSN", "Privacy only", "Unknown", "Inconsistent"] {
                precondition(network(name).isSecure)
                if snapshot.version == 3 {
                    precondition(network(name).hasUnsupportedSecurity)
                    precondition(!network(name).isConnectable)
                }
            }
            precondition(network("Blocked").isConnectable == (snapshot.version == 2))
            precondition(!network("DFS").isConnectable && network("DFS").requiresDfs)
            precondition(!network("WPA").isConnectable && network("WPA").isSecure)
            precondition(!network("Receive only").isConnectable)
            precondition(!network("Receive only").isChannelAvailable)
            precondition(network("Quote\" and \\ slash").isConnectable)
            let hidden = networks.filter { $0.hidden }
            precondition(hidden.count == 2)
            precondition(hidden[0].bssid != hidden[1].bssid)
            precondition(hidden[0].displayName != hidden[1].displayName)
            precondition(hidden.allSatisfy { $0.isSecure && $0.isConnectable })
            precondition(networks.allSatisfy { $0.ageMs == 1234 && $0.rssi == -50 })
        }
        // The old app treats only values 1 and 2 as secured.
        precondition(snapshots[0].entries.allSatisfy { $0.security <= 2 })
        precondition(snapshots[0].entries.first { $0.ssid == "Unsupported RSN" }?.security == 2)
        precondition(snapshots[0].entries.first { $0.ssid == "Privacy only" }?.security == 1)
        precondition(buildWirelessNetworks(from: snapshots[2]).allSatisfy {
            $0.isSecure && $0.hasUnsupportedSecurity && !$0.isConnectable
        })
        print("Scan security: production snapshot/bridge/Swift compatibility checks passed")
    }
}
