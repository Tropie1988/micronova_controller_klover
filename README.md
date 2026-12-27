# MicroNova Controller — Klover Style 180 Hydro

ESP8266 serial gateway and protocol research for the Klover Style 180 Idro pellet stove, developed at Cascina Malù. This repository is a fork of [philibertc/micronova_controller](https://github.com/philibertc/micronova_controller), with Klover-specific adaptations and experimental findings.

## Project status

The historical controller sketches are preserved in Git history; no current controller firmware is published yet. The newer experimental firmware v2.1.7 is not yet published: virtual power keys and endpoint guards were tested with the stove OFF on 27 December 2026. Control during WORK is not validated. Compatibility with other stove models is not established.

## Hardware and features

- NodeMCU ESP8266 with optoisolated MicroNova serial interface (1200 baud, 8N2, half-duplex).
- MQTT monitoring and Home Assistant integration.
- Water, external buffer probe and flue temperatures, stove state and effective power.
- Experimental selected-power readback and virtual display keys, with endpoint guards and feedback checks.
- Future work: reviewed firmware release, working-state validation, Modbus TCP and Siemens LOGO! integration.

## Verified register highlights

| Bank | Address | Meaning |
| --- | --- | --- |
| RAM | 0x21 | Stove state |
| RAM | 0x34 | Effective power |
| RAM | 0x03 | Water temperature |
| RAM | 0x4D | External buffer probe |
| RAM | 0x5A | Flue temperature |
| RAM | 0x51 | Water temperature setpoint |
| EEPROM | 0x7F | Selected power P1–P5 |

The selected and effective power are distinct. See the protocol notes for evidence, limitations and the corrected bank-inclusive checksum.

## Repository guide

| File | Purpose |
| --- | --- |
| [Research index](RESEARCH_INDEX.md) | Start here for the 2026 research |
| [HEX database](Micronova%20HEX%20database.txt) | Original register list plus verified additions |
| [Klover protocol](docs/KLOVER_STYLE_180.md) | Serial protocol and experimental key behavior |
| [Test log](docs/TEST_LOG_2026-12-27.md) | Recorded experimental results |
| [Navel 2.0 research](docs/NAVEL_2_RESEARCH.md) | Hardware and security observations |
| [Publication checklist](docs/PUBLICATION_CHECKLIST.md) | Safety, credentials and publication checks |
| [RAM scanner](tools/micronova_ram_scanner/) | Standalone diagnostic utility, untested revision |
| [Roadmap](ROADMAP.md) | Planned development |
| [Changelog](CHANGELOG.md) | Research and repository changes |

Historical sketches remain accessible in [Git history](https://github.com/Tropie1988/micronova_controller_klover/tree/3e3522cf8f40f62645dcd2d68f8c42688c4e5700). The standalone scanner is experimental and has not yet been compiled or hardware-tested.

## Safety

Experimental research on one appliance. Do not bypass combustion, thermal, alarm, startup or cooldown protections. Do not use direct EEPROM power writes or assume register compatibility across boards. The latest experimental key-control tests were performed only with the stove OFF. Failed or ambiguous feedback must stop automatic control.

## Credits and references

- [Philibert Cheminot — original controller](https://github.com/philibertc/micronova_controller), [hardware](https://github.com/philibertc/micronova_controller_pcb/), [wiki](https://github.com/philibertc/micronova_controller/wiki), [discussion](https://github.com/philibertc/micronova_controller/discussions/63).
- [Original hardware kits](https://www.tindie.com/products/philibertc/pellet-heater-controller/) and [support the original author](https://www.paypal.com/donate?hosted_button_id=Q48QBGGQTVGTG).
- [eni23](https://github.com/eni23/micronova-controller), independent protocol reference for a different stove.
- [RidiculousLab](https://ridiculouslab.altervista.org/en/micronova-protocol-converter/) and [fabrizioromanelli](https://github.com/fabrizioromanelli/Pellet-Stove-Control/blob/master/docs/other_micronova_boards.md) for protocol research.
- [@pedrware](https://github.com/pedrware) for the original mainboard photo and explanations.

## License
<a rel="license" href="http://creativecommons.org/licenses/by-nc-sa/4.0/"><img alt="Creative Commons License" style="border-width:0" src="https://i.creativecommons.org/l/by-nc-sa/4.0/88x31.png" /></a><br />This work is licensed under a <a rel="license" href="http://creativecommons.org/licenses/by-nc-sa/4.0/">Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International License</a>.
All previous commits [from this one (3 sept 2022)](https://github.com/philibertc/micronova_controller/commit/3b48e56f5a7b02a50885eb272f03c7dd73d8c4e8) are CC-BY-NC-ND and not CC-BY-NC-SA.

## Disclaimer
THIS SOFTWARE IS PROVIDED "AS IS" AND ANY EXPRESSED OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
