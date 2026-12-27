# MicroNova serial protocol: Klover Style 180 Idro

## Verified on the tested unit

Transport: half-duplex serial, **1200 baud, 8N2**. The tested adapter is an optoisolated ESP8266 (NodeMCU ESP-12E), using the hardware approach documented by [philibertc](https://github.com/philibertc/micronova_controller/wiki/How-to-build-it).

A read request consists of `[bank, address]`. The received frame is `[checksum, value]`. For confirmed reads, `checksum == (bank + address + value) & 0xFF`. On this unit bank `0x00` accesses RAM and `0x20` accesses EEPROM. This checksum formula was verified against repeated EEPROM reads; older experiments which omitted the bank rejected every EEPROM result.

| Bank | Address | Meaning | Evidence |
| --- | --- | --- | --- |
| RAM `00` | `21` | Stove state: `0` OFF, `4` WORK, `6` final cleaning observed | ESP read + HA history |
| RAM `00` | `34` | **Effective** combustion power stage, not user-selected power | P1→P2→P3→P2→P1 transitions in WORK |
| RAM `00` | `03` | Water temperature | Existing tested integration |
| RAM `00` | `4D` | External/puffer probe temperature | Existing tested integration |
| RAM `00` | `5A` | Flue temperature | Existing tested integration |
| RAM `00` | `51` | Water temperature setpoint | Existing tested integration |
| EEPROM `20` | `7F` | **User-selected** power level, integer 1–5 | P1→`01`, P3→`03`; command readback |
| EEPROM `20` | `FA` | Changing value not linked to power; likely clock minutes, as in other MicroNova mappings | P2 `08`, P5 `09`, P1 `12` as time passed |

Other models can use different locations. For example, the I023 family documents `EEPROM 0x30` for power on some variants, **not** on this Klover: `0x30` remained `00` at both P1 and P3.

### Virtual display keys through RAM 0x58

The following four-byte commands were observed to operate the on-stove UI while OFF:

| UI action | Bytes |
| --- | --- |
| Open power-setting menu / UP key | `80 58 50 28` |
| DOWN key, **only after opening the power menu** | `80 58 54 2C` |

**Increment:** `80 58 50 28` → 500 ms → `80 58 50 28`.  
**Decrement:** `80 58 50 28` → 500 ms → `80 58 54 2C`.

The main-screen DOWN key opens an *air* menu, rather than power setting, hence two DOWN transmissions do not decrement power. The device does not return a key-specific ACK; success is confirmed by three consistent EEPROM `0x7F` reads after transmission.

**The UI wraps at both endpoints.** P5 + UP becomes P1; P1 + DOWN becomes P5. Firmware v2.1.7 therefore blocks the commands in those positions before transmitting anything. Do **not** rely on wraparound for automated control.

A command may stop between the two keypresses if its repeated state read fails (`ABORTED KEY: OFF not confirmed before second press`). This is preferable to a blind second transmission. There is no automatic retry in the experimental key-control path.

### Safety and limitations

- The tested v2.1.7 virtual-key implementation explicitly **rejects commands unless state == 0 (OFF)**. Testing in state `4` requires a new separately reviewed firmware version; **do not claim a WORK-state test has succeeded**.
- Do not directly write `EEPROM 0x7F` to change power: using the stove's own UI handler avoids arbitrary parameter writes, though the controller may still persist changes internally.
- Observe real state, cooldown, alarm, and sensor behavior; preserve original combustion safety controls.
- Serial read failures, unknown state, ambiguous setpoints, and feedback mismatch must fail closed with no automatic retries.
- The minimum and maximum power must be enforced using reliable readback, not a local unverified shadow state.

### Sources

- [philibertc/micronova_controller](https://github.com/philibertc/micronova_controller)
- [eni23/micronova-controller](https://github.com/eni23/micronova-controller) — different stove, useful protocol comparison
- [RidiculousLab MicroNova work](https://www.ridiculouslab.com/arguments/iot/stufa/micronova_en.php/)
- [fabrizioromanelli: other MicroNova boards](https://github.com/fabrizioromanelli/Pellet-Stove-Control/blob/master/docs/other_micronova_boards.md)
