# Klover Navel 2.0 hardware investigation (separate branch of research)

The original Klover Navel 2.0 gateway was studied during the same investigation. **Do not upload its firmware dump, keys, or flash contents publicly.** The useful outcome was documentation of access points and security characteristics; the successful power-control approach uses the ESP8266 serial adapter, not reflashing Navel.

## Observed hardware

- MicroNova PCB marking: `COD.T009_3`.
- ESP32-WROOM-32 module; chip reported `ESP32-D0WDQ6 rev 1.0`, 4 MiB external SPI flash.
- CN5 UART access (user-numbered): 1 GND, 2 ESP32 TXD0, 3 RXD0.
- CN6 service access (user-numbered): 1 GPIO0 (BOOT), 2 EN (RESET), 3 3V3, 4 GND.
- The factory CN2 wiring and electrical rails require further verification; **do not infer voltage/pinout from wire color**.

![Annotated MicroNova COD.T009_3 PCB showing CN5 UART and CN6 service connections](navel2-t009-3-service-pinout.jpg)

*Figure 1 — Original Navel 2.0 PCB photographed and annotated at Cascina Malù. Connector numbering is user-defined; the rightmost handwritten numbers refer to physical ESP32-WROOM-32 module pads, not GPIO numbers. Pin assignments were established by continuity measurements. Only the first four CN6 pads were identified.*

The service setup used an external USB-UART with 3.3 V signaling. RX↔TX crossed, a single common GND, and Navel powered through its own 12 V adapter. **Neither USB-UART VCC nor 5 V was connected to the ESP32 3V3 rail.** GPIO0 and EN were temporarily grounded using pushbuttons to enter ROM download mode.

## Read-only flash/eFuse inspection

eFuse indicated `FLASH_CRYPT_CNT=1`, `FLASH_CRYPT_CONFIG=0xF`, `ABS_DONE_0=true` (Secure Boot v1), and download-mode encryption/decryption/cache disabled. These findings make arbitrary replacement firmware unsuitable without authorized keys and a compatible secure-boot process. No eFuse or flash writes were performed.

The 4 MiB flash was read in sixty-four 64 KiB pieces. Some reads initially failed integrity checks and were retried; **not every captured byte has independent device-level attestation**. The backup remains for private archival, not public dissemination.

## Display investigation

An older separate display PCB bore `COD.Q007_0`; its associated capacitive daughterboard `COD.Q008_0`. The main PCB includes a `HEF4051BT` analog multiplexer and an IR receiver with visible marking consistent with a 36 kHz Vishay component; the exact receiver identity remains **unconfirmed**. These observations informed key simulation research but the serial RAM `0x58` method was selected instead of infrared emission.

## Reproducibility and boundaries

Photos, original firmware, utility captures and eFuse raw output should remain in a **private evidence archive** until individually reviewed for credentials, hardware serials, MAC addresses, proprietary material, and personally identifying information. The annotated service-pinout photograph above is included as a public hardware reference; other evidence remains subject to individual review.
