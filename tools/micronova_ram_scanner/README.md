# MicroNova RAM scanner

Experimental standalone ESP8266 utility derived from the historical CoolTerm scanner. Not compiled or hardware-tested in this revision.

Use only with the stove OFF, the correct optoisolated interface and no other serial master connected. The operator must confirm OFF; this utility does not verify appliance state automatically. Do not connect ESP GPIO directly to the stove bus.

NodeMCU: D2 receiver enable (historical polarity), D3 RX, D4 TX. Stove serial 1200 8N2; USB console 115200 8N1. Confirm pinout and polarity against your adapter. See [original hardware guide](https://github.com/philibertc/micronova_controller/wiki/How-to-build-it).

In CoolTerm select the USB serial port, 115200 baud, 8N1, no flow control. Send SCAN followed by LF after confirming OFF. Capture the CSV output. One scan per command, RAM bank 00 only. INVALID means the response length or checksum was incorrect; it does not prove a register is absent. No register writes or Wi-Fi/MQTT dependencies.

The revision bounds the receive buffer, validates the requested address and requires explicit operator initiation. Historical source remains in Git history.
