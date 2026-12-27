// Adapted from the historical test2bis_read_all_addresses.ino in this fork.
// Original controller project: https://github.com/philibertc/micronova_controller
// See repository README for attribution and license. Experimental, read-only.
#include <SoftwareSerial.h>
SoftwareSerial StoveSerial;
#define ENABLE_RX D2

void readRegister(uint8_t address) {
  while (StoveSerial.available()) StoveSerial.read();
  digitalWrite(ENABLE_RX, HIGH);
  StoveSerial.write((uint8_t)0x00);
  delay(1);
  StoveSerial.write(address);
  digitalWrite(ENABLE_RX, LOW);
  delay(80);
  uint8_t rx[2] = {0, 0};
  size_t count = 0;
  while (StoveSerial.available()) {
    int b = StoveSerial.read();
    if (b < 0) break;
    if (count < sizeof(rx)) rx[count] = (uint8_t)b;
    ++count;
  }
  digitalWrite(ENABLE_RX, HIGH);
  if (count == 2 && rx[0] == (uint8_t)(address + rx[1]))
    Serial.printf("0x%02X,%u,OK\n", (unsigned)address, (unsigned)rx[1]);
  else
    Serial.printf("0x%02X,,INVALID\n", (unsigned)address);
}

void setup() {
  pinMode(ENABLE_RX, OUTPUT);
  digitalWrite(ENABLE_RX, HIGH);
  Serial.begin(115200);
  StoveSerial.begin(1200, SWSERIAL_8N2, D3, D4, false, 256);
  delay(2000);
  Serial.println("Read-only RAM scanner. Confirm stove OFF and type SCAN.");
}
void loop() {
  if (!Serial.available()) return;
  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  if (cmd != "SCAN") return;
  Serial.println("address,value,status");
  for (unsigned i = 0; i < 256; ++i) {
    readRegister((uint8_t)i);
    delay(100);
  }
  Serial.println("DONE");
}
