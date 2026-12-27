# v2.1.8-test — WORK State Validation

Experimental ESP8266 firmware for Klover Style 180 Idro, reported working by the maintainer; extended validation is ongoing. Other models are not validated. Based on [Philibert Cheminot's MicroNova Controller](https://github.com/philibertc/micronova_controller), CC BY-NC-SA 4.0.

## Setup

Use NodeMCU ESP8266, ESP8266 Arduino core, SoftwareSerial, WiFiManager and PubSubClient. Configure the MQTT broker and credentials, OTA password and Wi-Fi setup portal password before compiling. Use an appropriate optoisolated interface (1200 baud, 8N2); RX D3, TX D4, enable D2, provisioning button D5. Hold D5 low for six seconds at boot to reset Wi-Fi and open the configuration portal. Use a trusted isolated network and broker ACLs; never expose MQTT or OTA publicly. Discovery identifiers are fixed; multiple controllers require separate identifiers and topics.

## Experimental controls

Publish `POWER_UP` or `POWER_DOWN` to `micronova/debug/cmd` with retain disabled. Clear any previously retained command before connecting. Only OFF (0) and WORK (4) are accepted, with state checks, endpoint guards, 10-second cooldown and selected-power readback. No automatic retries or direct EEPROM power writes. The appliance may persist its own settings. Observe `micronova/powerset`, `micronova/flamepower`, `micronova/debug/status` and `micronova/debug/key_tx`. Scanner remains OFF-only. Water setpoint is monitoring only.

## Safety and limitations

Supervise initial tests at the appliance. Do not automate power changes yet, bypass appliance protections or assume compatibility with other boards. Stop testing on ambiguous feedback or unexpected behavior. The firmware is not a safety controller. The public source has configuration placeholders and has not been independently compiled or hardware-tested after sanitization. Long-term reliability and EEPROM endurance are not established.
