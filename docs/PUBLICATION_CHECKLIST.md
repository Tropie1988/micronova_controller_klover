# Publication, credits, and safety checklist

## Upstream attribution and license review

This repository is a **fork** of [philibertc/micronova_controller](https://github.com/philibertc/micronova_controller). The upstream README describes **CC BY-NC-SA 4.0** for its current work, and identifies a **CC BY-NC-ND** period preceding its September 2022 licensing change. Confirm the exact code revision and applicable license before publishing derivative firmware. Preserve upstream copyright and attribution.

[eni23/micronova-controller](https://github.com/eni23/micronova-controller) is an **independent technical reference** under **GPL-3.0**. Its code was not merged into this documentation branch. Do not assume GPL-3.0 code can be mixed into a CC BY-NC-SA-licensed firmware without verifying compatibility and permissions.

## Before publishing a firmware artifact

- [ ] Scrub hard-coded MQTT broker usernames, passwords and IP addresses; use example values or a non-committed local configuration.
- [ ] Replace or externalize OTA passwords and Wi-Fi provisioning AP passwords.
- [ ] Review Home Assistant identifiers, device IDs, hostnames, captured serial logs and photographs for private details.
- [ ] Never publish original Navel flash dumps, private keys, secret material, or proprietary manufacturer firmware.
- [ ] Confirm copyright and licensing of every third-party code portion and reference.
- [ ] Compile the exact sanitized release; compare its behavior with the privately tested version.
- [ ] Clearly mark tests done with stove **OFF** versus **WORK**; do not convert hypotheses into proven compatibility.
- [ ] Publish rollback guidance and fail-closed behavior; provide no commands that bypass thermal/cooldown interlocks.

## Design rules for future automation

- Validate current state and selected power `EEPROM 0x7F` before transmission.
- Respect cyclic UI boundaries P1/P5 with explicit no-transmit guards.
- Verify every requested step through repeated readback; on mismatch, abort and alert, not retry blindly.
- Use limits, dwell, hysteresis and rate control for unattended changes.
- Avoid arbitrary EEPROM writes and undocumented changes to fuel/combustion/calibration parameters.
- Stoves are heat-producing appliances. This experimental software is not an alternative to the manufacturer's control and protection systems.
