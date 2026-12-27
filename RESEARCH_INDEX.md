# Klover Style 180 / MicroNova research (December 2026)

This is the research index for the Cascina Malù Klover Style 180 Idro integration. It extends an existing [fork of philibertc/micronova_controller](https://github.com/philibertc/micronova_controller). A second important technical reference is [eni23/micronova-controller](https://github.com/eni23/micronova-controller).

**Status:** experimental, tested on one stove. The latest local ESP8266 firmware is **v2.1.7**; it is **NOT yet published in this fork** pending credential removal, source review, and a working-state safety test. Its virtual-key power commands have only been validated with the stove **OFF**. Do not assume stove model compatibility.

- [Klover-specific protocol findings](docs/KLOVER_STYLE_180.md)
- [Experimental test log](docs/TEST_LOG_2026-12-27.md)
- [Navel 2.0 hardware reverse-engineering notes](docs/NAVEL_2_RESEARCH.md)
- [Publication safety and credits](docs/PUBLICATION_CHECKLIST.md)

**Scope:** serial interfacing, protocol characterization, read-only register discovery, simulation of display keypresses, MQTT/Home Assistant observability, and eventual PLC integration. This project does not bypass combustion safety interlocks, thermal protections, startup or cooldown.

**Contributions welcome** once the firmware has been sanitized and licensed appropriately. If your stove differs, confirm the protocol and register map before attempting any write. 
