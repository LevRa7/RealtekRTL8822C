# v0.0.6 Bluetooth coexistence audit

The Bluetooth function is separate from this PCIe Wi-Fi kext. This release
does not load Bluetooth firmware, bind a Bluetooth USB device, or provide a
Bluetooth data path. The audit concerns shared radio arbitration and power
state only.

The Linux reference is the sibling `rtw88` checkout, principally
`rtw8822c.c`, `coex.c`, `fw.c`, `reg.h`, and `pci.c`.

| Area | Source finding and v0.0.6 treatment |
| --- | --- |
| PTA initialization | The Linux reference has a larger BT report/TDMA/antenna state machine. v0.0.6 retains the WLAN-only grant policy: WLAN owner, WLAN grants forced high, BT grants forced low (`Ind38=0x00007703`), and scoreboard `0x8003`. |
| Scan | The scan transaction sends H2C `0x59` only if the firmware advertises `FW_FEATURE_NOTIFY_SCAN`. Completion closes the firmware notification and restores receive/DIG state before a pending association starts. Scan does not add separate coexistence-scoreboard writes. |
| RF calibration | IQK/TXGAPK retain the existing `H2C_CMD_WIFI_CALIBRATION` start/stop handshake and BT-idle polling. Calibration behavior is not replaced by a Bluetooth implementation. |
| Lifecycle | Connected and disconnected scans both terminate on interface disable, suspend, or stop. Resume still reloads firmware and resets H2C sequence/mailbox rotation before restoring the normal MAC/PHY path. |
| PCI and interrupts | The exact RTL8822CE PCI match, ASPM restriction, DMA policy, RX budget, and Linux RTL8822C interrupt mask remain the active baseline. No Bluetooth USB ownership or interrupt routing is changed. |

The retained WLAN-only policy can interfere with Bluetooth radio use. This
audit neither fixes nor proves the reported Bluetooth interaction. It does not
prove Bluetooth functionality on a particular board.
Hardware acceptance must compare Bluetooth availability and traffic before
and after loading the v0.0.6 Wi-Fi kext, on both Wi-Fi bands and through one
scan and sleep/wake cycle. Existing Wi-Fi throughput and WPA2/BA behavior must
remain intact. Full dynamic Linux BT-profile/TDMA coexistence policy is not
claimed by this patch.
