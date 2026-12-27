// Based on MicroNova Controller by Philibert Cheminot (https://github.com/philibertc/micronova_controller).
// Klover adaptation and experimental changes: Cascina Malù. CC BY-NC-SA 4.0.
// Klover Style 180 Idro - Arduino/MQTT robusto (versione test)
// v2.1.8: test potenza OFF/WORK; stato invariato prima di entrambi i frame.
// Protocollo Micronova e sequenza di lettura UART invariati.

#define mqtt_server "192.XXX.XXX.XXX"
#define mqtt_port 1883
#define mqtt_topic "micronova"
#define mqtt_user "mqtt_user_here"
#define mqtt_pass "mqtt_password_here"
#define hydro_mode 1
// Per sicurezza ON ammesso solo da stato 0. Impostare 1 solo dopo verifica del significato di 7 (Standby).
#define ALLOW_ON_FROM_STANDBY 0

#include <ESP8266WiFi.h>
#include <SoftwareSerial.h>
SoftwareSerial StoveSerial;
#define SERIAL_MODE SWSERIAL_8N2 //8 data bits, parity none, 2 stop bits
#define RESET_PIN D5
#define RX_PIN D3
#define TX_PIN D4
#define ENABLE_RX D2

#include <ArduinoOTA.h>
#include <WiFiManager.h>
#include <PubSubClient.h>

WiFiClient espClient;
PubSubClient client(espClient);

// Stato seriale: nessun comando senza una lettura valida e recente.
uint8_t stoveState = 255;  // 255 = sconosciuto, mai interpretarlo come OFF!
bool stoveStateValid = false;
uint32_t stoveStateUpdatedMs = 0;
uint32_t lastPollMs = 0;
uint32_t lastWifiTryMs = 0;
uint32_t lastMqttTryMs = 0;
bool otaStarted = false;
bool lastWifiWasConnected = false;
uint32_t lastCommandMs = 0;
uint8_t lastCommandKind = 0; // 1 = ON, 2 = OFF

const uint32_t POLL_INTERVAL_MS = 25000UL;
const uint32_t STOVE_STATE_MAX_AGE_MS = 70000UL;
const uint32_t WIFI_RETRY_MS = 15000UL;
const uint32_t MQTT_RETRY_MS = 5000UL;
const uint32_t WIFI_RESET_HOLD_MS = 6000UL;

bool stateFresh() {
    return stoveStateValid &&
           (uint32_t)(millis() - stoveStateUpdatedMs) <= STOVE_STATE_MAX_AGE_MS;
}


#define pong_topic mqtt_topic "/pong"
#define state_topic mqtt_topic "/state"
#define tempset_topic mqtt_topic "/tempset"
#define onoff_topic mqtt_topic "/onoff"
#define ambtemp_topic mqtt_topic "/ambtemp" //Puffer Probe
#define fumetemp_topic mqtt_topic "/fumetemp"
#define flame_topic mqtt_topic "/flamepower"
#define watertemp_topic mqtt_topic "/watertemp"
#define waterset_topic mqtt_topic "/waterset"
#define in_topic mqtt_topic "/intopic"

#define device_information "{\"manufacturer\": \"Malù Software Studio\",\"identifiers\": [\"7a396f39-80d2-493b-8e8e-31a70e700bc6\"],\"model\": \"Micronova Controller\",\"name\": \"Micronova Controller\",\"sw_version\": \"2026 v2.1.8 WORK State Validation\"}"

//0 - OFF, 1 - Starting, 2 - Pellet loading, 3 - Ignition, 4 - Work, 5 - Brazier cleaning, 6 - Final cleaning, 7 - Standby, 8 - Pellet missing alarm, 9 - Ignition failure alarm, 10 - Alarms (to be investigated)

//Checksum: Code+Address+Value on hexadecimal calculator

const uint8_t stoveOn[4] = {0x80, 0x21, 0x01, 0xA2};
const uint8_t stoveOff[4] = {0x80, 0x21, 0x06, 0xA7};
// Il comando forzato 0x00 non viene esposto da MQTT: evita di bypassare la pulizia finale.

#define stoveStateAddr 0x21
#define ambTempAddr 0x4d //puffer
#define tempSetAddr 0x7D
#define fumesTempAddr 0x5A
#define flamePowerAddr 0x34
#define waterTempAddr 0x03
#define waterSetAddr 0x51
uint8_t tempSet, flamePower, waterTemp, waterSet;
int16_t fumesTemp;
float ambTemp;
char stoveRxData[2]; //When the heater is sending data, it sends two bytes: a checksum and the value

// Wi-Fi: solo STA nei riavvii normali. Il router può accendersi anche molto dopo.
// Le credenziali sono quelle già registrate dal vecchio WiFiManager nella flash.
void setup_wifi() {
    WiFi.persistent(false);  // i tentativi non riscrivono continuamente la flash
    WiFi.mode(WIFI_STA);     // non creare automaticamente un Access Point
    WiFi.setAutoReconnect(true);
    WiFi.hostname(mqtt_topic);
    WiFi.begin();           // riutilizza SSID/password memorizzati in flash
    lastWifiTryMs = millis();
}

// Procedura Wi-Fi manuale: SOLO con D5 tenuto LOW per 6 s durante l'avvio.
// D5 nell'originale era già il tasto di reset Wi-Fi. Non usare ISR con operazioni flash.
void checkWiFiProvisioningAtBoot() {
    if (digitalRead(RESET_PIN) != LOW) return;
    const uint32_t start = millis();
    while (digitalRead(RESET_PIN) == LOW &&
           (uint32_t)(millis() - start) < WIFI_RESET_HOLD_MS) {
        delay(25);
    }
    if ((uint32_t)(millis() - start) < WIFI_RESET_HOLD_MS) return;
    Serial.println(F("Ripristino Wi-Fi richiesto da D5: avvio configurazione"));
    WiFiManager manager;
    manager.resetSettings(); // solo con pressione fisica prolungata
    manager.setConfigPortalTimeout(180);
    manager.startConfigPortal("Klover-WiFi-Setup", "setup_password_here");
    delay(250);
    ESP.restart();
}

// Pubblica discovery Home Assistant senza cambiare i vecchi unique_id.
void publishDiscovery() {
      Serial.println("Creating topics for HomeAssistant");

      String switch_topic = "homeassistant/switch/Micronova/Controller/config";
      String switch_payload = "{\"name\": \"Controller\", \"command_topic\": \"" in_topic "\", \"state_topic\": \"" onoff_topic "\", \"availability_topic\": \"" pong_topic "\", \"payload_available\": \"Connesso\", \"payload_not_available\": \"Disconnesso\", \"payload_on\": \"ON\", \"payload_off\": \"OFF\", \"state_on\": \"ON\", \"state_off\": \"OFF\", \"retain\":false, \"optimistic\": false, \"qos\": 0, \"icon\": \"mdi:fire\", \"unique_id\": \"d5668e9c-843c-4330-ae53-a5bd135a4412\", \"device\": " device_information "}";
      client.publish(switch_topic.c_str(), switch_payload.c_str(), true);

      String sensor_topic = "homeassistant/sensor/Micronova/Controller/config";
      String sensor_payload = "{\"name\": \"Controller\", \"state_topic\": \"" pong_topic "\", \"qos\": 0, \"icon\": \"mdi:power\", \"unique_id\": \"0038ec49-3921-4f1b-9fa9-71acb04052fa\",\"device\": " device_information "}";
      client.publish(sensor_topic.c_str(), sensor_payload.c_str(), true);

      String temperature_sensor_topic = "homeassistant/sensor/Micronova/Temperature/config";
      String temperature_sensor_payload = "{\"name\": \"Temperature\", \"state_topic\": \"" ambtemp_topic "\", \"qos\": 0, \"device_class\": \"temperature\", \"state_class\": \"measurement\", \"unit_of_measurement\": \"°C\", \"icon\": \"mdi:thermometer\", \"unique_id\": \"9db3245e-6ace-4d14-ac07-844cd68d245c\",\"device\": " device_information "}";
      client.publish(temperature_sensor_topic.c_str(), temperature_sensor_payload.c_str(), true);

      String fumes_temperature_sensor_topic = "homeassistant/sensor/Micronova/FumesTemperature/config";
      String fumes_temperature_sensor_payload = "{\"name\": \"Fumes Temperature\", \"state_topic\": \"" fumetemp_topic "\", \"qos\": 0, \"device_class\": \"temperature\", \"state_class\": \"measurement\", \"unit_of_measurement\": \"°C\", \"icon\": \"mdi:thermometer\", \"unique_id\": \"3c72e1cf-bc22-499e-9f85-7c7e960f9a95\",\"device\": " device_information "}";
      client.publish(fumes_temperature_sensor_topic.c_str(), fumes_temperature_sensor_payload.c_str(), true);

      String state_sensor_topic = "homeassistant/sensor/Micronova/State/config";
      String state_sensor_payload = "{\"name\": \"State\", \"state_topic\": \"" state_topic "\", \"qos\": 0, \"icon\": \"mdi:fire-alert\", \"unique_id\": \"62fe5080-7668-409b-8451-323364b42eff\",\"device\": " device_information "}";
      client.publish(state_sensor_topic.c_str(), state_sensor_payload.c_str(), true);

      String flame_power_sensor_topic = "homeassistant/sensor/Micronova/FlamePower/config";
      String flame_power_sensor_payload = "{\"name\": \"Flame Power\", \"state_topic\": \"" flame_topic "\", \"qos\": 0, \"icon\": \"mdi:fire\", \"unique_id\": \"c3aecb86-66e2-4358-bccb-e3b620f3d28b\",\"device\": " device_information "}";
      client.publish(flame_power_sensor_topic.c_str(), flame_power_sensor_payload.c_str(), true);


      if (hydro_mode == 1)
      {
        String water_temperature_sensor_topic = "homeassistant/sensor/Micronova/WaterTemperature/config";
        String water_temperature_sensor_payload = "{\"name\": \"Water Temperature\", \"state_topic\": \"" watertemp_topic "\", \"qos\": 0, \"device_class\": \"temperature\", \"state_class\": \"measurement\", \"unit_of_measurement\": \"°C\", \"icon\": \"mdi:coolant-temperature\", \"unique_id\": \"7eb9a6b2-8e26-49f0-b75a-dd97f537d856\",\"device\": " device_information "}";
        client.publish(water_temperature_sensor_topic.c_str(), water_temperature_sensor_payload.c_str(), true);

        String water_set_sensor_topic = "homeassistant/sensor/Micronova/WaterSet/config";
        String water_set_sensor_payload = "{\"name\": \"Water Set Temperature\", \"state_topic\": \"" waterset_topic "\", \"qos\": 0, \"device_class\": \"temperature\", \"state_class\": \"measurement\", \"unit_of_measurement\": \"°C\", \"icon\": \"mdi:thermometer\", \"unique_id\": \"2e272bb3-7b55-4867-bf2a-b8772d0ae34d\", \"device\": " device_information "}";
        client.publish(water_set_sensor_topic.c_str(), water_set_sensor_payload.c_str(), true);
      }

      // Rimuove il sensore di pressione dal Discovery HA: 0x3C restituisce sempre 0.
      // Rimuove anche l'eventuale misura retained dal broker per non lasciare 0 bar obsoleti.
      client.publish("homeassistant/sensor/Micronova/WaterPressure/config", "", true);
      client.publish("micronova/waterpres", "", true);

      Serial.println("HomeAssistant topics created.");
}



// Diagnostic reads only. Never forwards arbitrary serial commands.
#define DBG_RAW mqtt_topic "/debug/power_raw"
#define DBG_CMD mqtt_topic "/debug/cmd"
#define DBG_STATUS mqtt_topic "/debug/status"
#define DBG_DUMP mqtt_topic "/debug/dump"
#define DBG_DIFF mqtt_topic "/debug/diff"
#define DBG_TRACE mqtt_topic "/debug/trace"
#define DBG_KEYTX mqtt_topic "/debug/key_tx"
#define POWER_SET_TOPIC mqtt_topic "/powerset"

// Lettura verificata, senza scritture EEPROM.
bool readChecked(uint8_t bank, uint8_t addr, uint8_t &value) {
    digitalWrite(ENABLE_RX,HIGH);
    while (StoveSerial.available()) StoveSerial.read();
    StoveSerial.write(bank); delay(1); StoveSerial.write(addr);
    digitalWrite(ENABLE_RX,LOW); delay(bank ? 60 : 80);
    uint8_t rx[2]={0,0}; unsigned int n=0;
    while (StoveSerial.available()) { int v=StoveSerial.read(); if(n<2) rx[n]=(uint8_t)v; ++n; }
    digitalWrite(ENABLE_RX,HIGH);
    if(n!=2 || (uint8_t)(rx[0]-rx[1]-bank)!=addr) return false;
    value=rx[1]; return true;
}
bool readPowerSet(uint8_t &value) {
    uint8_t a,b,c;
    if(!readChecked(0x20,0x7F,a) || !readChecked(0x20,0x7F,b) || !readChecked(0x20,0x7F,c)) return false;
    if(a!=b || a!=c || a<1 || a>5) return false;
    value=a; return true;
}
uint32_t lastVirtualKeyMs = 0;
const uint32_t VIRTUAL_KEY_COOLDOWN_MS = 10000UL;
uint8_t baseline[2][256], snapshot[256];
bool baselineValid[2][256], snapshotValid[256];
bool baselineReady[2] = {false, false};
bool scanActive = false, scanCompare = false, scanSingle = false;
uint8_t scanAttempt = 0, scanFirst = 0;
bool scanConsistent = true;
uint8_t scanBank = 0;
uint16_t scanAddress = 0, scanErrors = 0, scanChanges = 0;
uint32_t scanLast = 0;
bool otaBusy = false;
uint8_t scanState = 255, baselineState[2] = {255,255};
bool scanStateAllowed() { return stateFresh() && stoveState == 0; }
void stopScan(const char* reason) {
    scanActive = false;
    if (client.connected()) client.publish(DBG_STATUS, reason, false);
}
void debugCommand(const byte* payload, unsigned int length) {
    if (!length || length > 24) return;
    char cmd[25] = {};
    memcpy(cmd, payload, length);
    if (!strcmp(cmd, "STOP")) { stopScan("STOPPED"); return; }
    if (scanActive) { client.publish(DBG_STATUS,"REJECTED: scanner busy",false); return; }
    if (otaBusy) { client.publish(DBG_STATUS,"REJECTED: OTA busy",false); return; }
    if (!stateFresh()) { client.publish(DBG_STATUS,"REJECTED: state stale or unknown",false); return; }
    // Test limitato agli stati OFF (0) e WORK (4), con comandi fissi e rate limit.
    // 0x80 e' WRITE RAM, non EEPROM. La semantica di RAM 0x58
    // resta da validare sulla centralina Klover: due frame per richiesta.
    if (!strcmp(cmd,"POWER_UP") || !strcmp(cmd,"POWER_DOWN")) {
        const uint8_t initialState = stoveState;
        if (initialState != 0 && initialState != 4) { client.publish(DBG_STATUS,"REJECTED KEY: state not OFF/WORK",false); return; }
        if (lastVirtualKeyMs && (uint32_t)(millis()-lastVirtualKeyMs)<VIRTUAL_KEY_COOLDOWN_MS) {
            client.publish(DBG_STATUS,"REJECTED KEY: cooldown 10s",false); return;
        }
        const uint8_t key = !strcmp(cmd,"POWER_UP") ? 0x50 : 0x54;
        const uint8_t openFrame[4] = {0x80,0x58,0x50,0x28};
        const uint8_t frame[4] = {0x80,0x58,key,(uint8_t)(0x80+0x58+key)};
        uint8_t before=0, after=0, actualState=255;
        if (!readPowerSet(before) || !readChecked(0x00,0x21,actualState) || actualState!=initialState) {
            client.publish(DBG_STATUS,"REJECTED KEY: invalid setpoint or initial state not confirmed",false); return;
        }
        client.publish(POWER_SET_TOPIC,String(before).c_str(),true);
        // Il display ha selezione ciclica: non inviare alcun frame ai limiti.
        const bool increasing = key == 0x50;
        if ((increasing && before == 5) || (!increasing && before == 1)) {
            client.publish(DBG_STATUS, increasing ? "KEY BLOCKED: upper limit P5" : "KEY BLOCKED: lower limit P1", false);
            return;
        }
        const uint8_t expected = increasing ? before + 1 : before - 1;
        lastVirtualKeyMs=millis();
        for (uint8_t press=0;press<2;press++) {
            if (press) {
                delay(500);
                if (!readChecked(0x00,0x21,actualState) || actualState!=initialState) {
                    client.publish(DBG_STATUS,"ABORTED KEY: initial state not confirmed before second press",false); return;
                }
            }
            digitalWrite(ENABLE_RX,HIGH);
            while (StoveSerial.available()) StoveSerial.read();
            const uint8_t* txFrame = press == 0 ? openFrame : frame;
            for (uint8_t i=0;i<4;i++) { StoveSerial.write(txFrame[i]); delay(1); }
        }
        lastVirtualKeyMs=millis();
        char info[112];
        snprintf(info,sizeof(info),"TX RAM KEY %s frames=80 58 50 28 / %02X %02X %02X %02X count=2 state=%u (NO_ACK)",cmd,frame[0],frame[1],frame[2],frame[3],(unsigned)initialState);
        client.publish(DBG_KEYTX,info,false);
        delay(700);
        if (readPowerSet(after)) {
            client.publish(POWER_SET_TOPIC,String(after).c_str(),true);
            if (after == expected) {
                snprintf(info,sizeof(info),"KEY RESULT before=%u after=%u delta=%d",(unsigned)before,(unsigned)after,(int)after-(int)before);
            } else {
                snprintf(info,sizeof(info),"KEY MISMATCH before=%u expected=%u after=%u (NO RETRY)",(unsigned)before,(unsigned)expected,(unsigned)after);
            }
            client.publish(DBG_STATUS,info,false);
        } else client.publish(DBG_STATUS,"KEY SENT: setpoint verification failed",false);
        lastPollMs = millis() - (POLL_INTERVAL_MS - 1500UL);
        return;
    }
    if (stoveState != 0) { client.publish(DBG_STATUS,"REJECTED: stove not OFF",false); return; }
    bool compare = !strcmp(cmd,"COMPARE_RAM") || !strcmp(cmd,"COMPARE_EEPROM");
    bool base = !strcmp(cmd,"BASELINE_RAM") || !strcmp(cmd,"BASELINE_EEPROM");
    bool single = strlen(cmd)==11 && (!strncmp(cmd,"READ_RAM_",9) || !strncmp(cmd,"READ_EEP_",9));
    unsigned int address = 0;
    if (single) {
        for (unsigned int i=9;i<11;++i) {
            char c=cmd[i];
            if (c>='0' && c<='9') address=address*16+c-'0';
            else if (c>='A' && c<='F') address=address*16+c-'A'+10;
            else { client.publish(DBG_STATUS,"REJECTED: use uppercase hex address",false); return; }
        }
    }
    if (!compare && !base && !single) { client.publish(DBG_STATUS,"REJECTED: unknown command",false); return; }
    scanBank = (strstr(cmd,"EEPROM") || !strncmp(cmd,"READ_EEP_",9)) ? 1 : 0;
    if (compare && (!baselineReady[scanBank] || baselineState[scanBank] != stoveState)) {
        client.publish(DBG_STATUS,"NO_BASELINE",false); return;
    }
    scanState = stoveState;
    if (base) baselineReady[scanBank] = false;
    scanCompare = compare; scanSingle = single; scanAddress = address; scanErrors = scanChanges = 0;
    scanAttempt=0; scanConsistent=true;
    memset(snapshotValid,0,sizeof(snapshotValid));
    scanActive = true; scanLast = millis();
    client.publish(DBG_STATUS,cmd,false);
}
void serviceScan() {
    if (!scanActive) return;
    if (otaBusy || !client.connected() || !scanStateAllowed() || stoveState != 0 || stoveState != scanState) {
        stopScan("ABORTED"); return;
    }
    if ((uint32_t)(millis()-scanLast)<200UL) return;
    scanLast=millis();
    const uint8_t addr = (uint8_t)scanAddress;
    const uint8_t bank = scanBank ? 0x20 : 0x00;
    while (StoveSerial.available()) StoveSerial.read();
    StoveSerial.write(bank); delay(1); StoveSerial.write(addr);
    digitalWrite(ENABLE_RX,LOW); delay(scanBank ? 60 : 80);
    uint8_t rx[2]={0,0}; unsigned int count=0;
    while (StoveSerial.available()) {
        int v=StoveSerial.read(); if(count<2) rx[count]=(uint8_t)v; ++count;
    }
    digitalWrite(ENABLE_RX,HIGH);
    // Checksum includes bank, address and value (modulo 256).
    bool valid=count==2 && (uint8_t)(rx[0]-rx[1]-bank)==addr;
    if (scanSingle || !valid) {
        char trace[144];
        snprintf(trace,sizeof(trace),"bank=%02X addr=%02X try=%u n=%u rx=%02X,%02X decoded=%02X valid=%u",
            bank,addr,(unsigned)(scanAttempt+1),count,rx[0],rx[1],(uint8_t)(rx[0]-rx[1]-bank),(unsigned)valid);
        if (!client.publish(DBG_TRACE,trace,false)) {stopScan("PUBLISH_FAILED");return;}
    }
    if (!valid || (scanAttempt && rx[1]!=scanFirst)) scanConsistent=false;
    if (!scanAttempt) scanFirst=rx[1];
    if (++scanAttempt<3) return;
    valid=scanConsistent;
    scanAttempt=0; scanConsistent=true;
    if (scanSingle) {
        char result[96];
        snprintf(result,sizeof(result),"DONE READ bank=%02X addr=%02X stable=%u value=%02X",bank,addr,(unsigned)valid,scanFirst);
        stopScan(result); return;
    }
    snapshotValid[addr]=valid; snapshot[addr]=scanFirst;
    char msg[120];
    if(valid) {
        snprintf(msg,sizeof(msg),"%02X,%02X,%02X",bank,addr,scanFirst);
        if(!client.publish(DBG_DUMP,msg,false)) {stopScan("PUBLISH_FAILED");return;}
        if(scanCompare && baselineValid[scanBank][addr] && baseline[scanBank][addr]!=scanFirst) {
            ++scanChanges;
            snprintf(msg,sizeof(msg),"%02X,%02X,%02X,%02X",bank,addr,baseline[scanBank][addr],scanFirst);
            if(!client.publish(DBG_DIFF,msg,false)) {stopScan("PUBLISH_FAILED");return;}
        }
    } else ++scanErrors;
    if(++scanAddress==256) {
        if(!scanCompare && scanErrors<256) {
            memcpy(baseline[scanBank],snapshot,sizeof(snapshot));
            memcpy(baselineValid[scanBank],snapshotValid,sizeof(snapshotValid));
            baselineState[scanBank]=scanState;
            baselineReady[scanBank]=true;
        }
        snprintf(msg,sizeof(msg),"DONE bank=%02X valid=%u invalid=%u changes=%u",bank,256-scanErrors,scanErrors,scanChanges);
        stopScan(msg);
    }
}

void reconnectMqttOnce() {
    if (WiFi.status() != WL_CONNECTED || client.connected()) return;
    const uint32_t now = millis();
    if ((uint32_t)(now - lastMqttTryMs) < MQTT_RETRY_MS) return;
    lastMqttTryMs = now;
    String clientId = String("Micronova-") + String(ESP.getChipId(), HEX);
    Serial.println(F("Tentativo connessione MQTT..."));
    const bool connected = client.connect(clientId.c_str(), mqtt_user, mqtt_pass,
                                           pong_topic, 0, true, "Disconnesso");
    if (!connected) {
        Serial.printf("MQTT non raggiungibile: codice %d\n", client.state());
        return;
    }
    Serial.println(F("MQTT connesso"));
    publishDiscovery();
    // Svuota eventuale comando ON RETAINED di un vecchio client: non va mai riprodotto al reboot.
    if (!client.publish(in_topic, "", true)) {
        Serial.println(F("Impossibile svuotare comando retained: subscription negata"));
        client.disconnect();
        return;
    }
    if (!client.subscribe(in_topic)) {
        Serial.println(F("Errore sottoscrizione comandi MQTT"));
        client.disconnect();
        return;
    }
    if (client.publish(DBG_CMD, "", true)) client.subscribe(DBG_CMD);
    // Il topic di disponibilità diventa Connesso SOLO dopo una lettura seriale valida.
    client.publish(pong_topic, "Disconnesso", true);
}

void serviceNetwork() {
    const uint32_t now = millis();
    const bool wifiOK = WiFi.status() == WL_CONNECTED;
    if (!wifiOK) {
        if (lastWifiWasConnected) {
            client.disconnect();
            if (otaStarted) ArduinoOTA.end();
            otaStarted = false;
        }
        lastWifiWasConnected = false;
        if ((uint32_t)(now - lastWifiTryMs) >= WIFI_RETRY_MS) {
            lastWifiTryMs = now;
            Serial.println(F("Wi-Fi assente; ritento connessione in modalita STA..."));
            WiFi.reconnect();
        }
        return;
    }
    if (!lastWifiWasConnected) {
        lastWifiWasConnected = true;
        Serial.print(F("Wi-Fi connesso, IP: "));
        Serial.println(WiFi.localIP());
        lastMqttTryMs = now - MQTT_RETRY_MS;
    }
    if (!otaStarted) {
        ArduinoOTA.setHostname(mqtt_topic);
        ArduinoOTA.setPassword("ota_password_here"); // password OTA originale: consigliato personalizzarla
        ArduinoOTA.onStart([](){ otaBusy = true; stopScan("OTA"); });
        ArduinoOTA.onEnd([](){ otaBusy = false; });
        ArduinoOTA.onError([](ota_error_t error){ (void)error; otaBusy = false; });
        ArduinoOTA.begin();
        otaStarted = true;
    }
    if (!client.connected()) reconnectMqttOnce();
    if (client.connected()) client.loop();
    ArduinoOTA.handle();
}

void publishStoveState(const char *state, bool isOn) {
    if (!client.connected()) return;
    client.publish(state_topic, state, true);
    client.publish(onoff_topic, isOn ? "ON" : "OFF", true);
    client.publish(pong_topic, "Connesso", true);
}

void writeStoveCommand(const uint8_t bytes[4]) {
    // I quattro byte vengono inviati con l'identico timing Arduino originale.
    for (uint8_t i = 0; i < 4; ++i) {
        StoveSerial.write(bytes[i]);
        delay(1);
    }
    // Non pubblicare uno stato ottimistico; la centralina dovra confermarlo.
    lastPollMs = millis() - (POLL_INTERVAL_MS - 1500UL);
}

void callback(char *topic, byte *payload, unsigned int length) {
    if (strcmp(topic, DBG_CMD) == 0) { debugCommand(payload, length); return; }
    if (strcmp(topic, in_topic) != 0) return;
    if (length == 0 || length > 3) return;
    char cmd[4] = {0};
    memcpy(cmd, payload, length);
    // Accettiamo soltanto payload esatti, senza letture fuori dai limiti.
    const bool wantOn = (strcmp(cmd, "ON") == 0 || strcmp(cmd, "1") == 0);
    const bool wantOff = (strcmp(cmd, "OFF") == 0 || strcmp(cmd, "0") == 0);
    if (!wantOn && !wantOff) {
        Serial.println(F("Comando MQTT non riconosciuto/ignorato"));
        return;
    }
    if (scanActive) stopScan("NORMAL_COMMAND");
    if (!stateFresh()) {
        Serial.println(F("Comando IGNORATO: stato seriale non valido o scaduto"));
        return;
    }
    const uint8_t kind = wantOn ? 1 : 2;
    if (lastCommandKind == kind &&
        (uint32_t)(millis() - lastCommandMs) < 10000UL) {
        Serial.println(F("Comando duplicato ignorato (10 secondi)"));
        return;
    }
    if (wantOn) {
        // SOLO da OFF reale. Riavvio da Standby 7 disabilitato per impostazione predefinita.
        const bool onPermitted = (stoveState == 0) ||
                                 (ALLOW_ON_FROM_STANDBY == 1 && stoveState == 7);
        if (!onPermitted) {
            Serial.printf("ON negato: stato centralina=%u\n", stoveState);
            return;
        }
        Serial.println(F("Richiesta ON da stato OFF valido"));
        lastCommandKind = kind;
        lastCommandMs = millis();
        writeStoveCommand(stoveOn);
        return;
    }
    // OFF normale solo in stati operativi; vietato forzare l'arresto in pulizia finale.
    if (stoveState >= 1 && stoveState <= 5) {
        Serial.println(F("Richiesta OFF normale in esecuzione"));
        lastCommandKind = kind;
        lastCommandMs = millis();
        writeStoveCommand(stoveOff);
    } else {
        Serial.printf("OFF ignorato: stato centralina=%u\n", stoveState);
    }
}

void checkStoveReply()
{
    uint8_t rxCount = 0;
    stoveRxData[0] = 0x00;
    stoveRxData[1] = 0x00;
    while (StoveSerial.available()) {
        const int received = StoveSerial.read();
        if (rxCount < 2) stoveRxData[rxCount] = static_cast<char>(received);
        if (rxCount < 255) rxCount++; // Evita overflow del buffer di due byte.
    }
    digitalWrite(ENABLE_RX, HIGH);
    if (rxCount == 2) {
        const uint8_t val = static_cast<uint8_t>(stoveRxData[1]);
        const uint8_t checksum = static_cast<uint8_t>(stoveRxData[0]);
        byte param = checksum - val;
        Serial.printf("Param=%01x value=%01x ", param, val);
        switch (param)
        {
        case stoveStateAddr:
            if (scanActive && val != scanState) stopScan("STATE_CHANGED");
            if (val > 10) {
                Serial.printf("Stato non valido: %u\n", val);
                break;
            }
            stoveState = val;
            stoveStateValid = true;
            stoveStateUpdatedMs = millis();
            // ON: stati 1-5 (inclusa pulizia braciere); OFF: 0 e stati 6-10.
            // 7 Standby resta OFF come nel firmware Arduino originale.
            switch (stoveState) {
                case 0: publishStoveState("Off", false); break;
                case 1: publishStoveState("Accensione", true); break;
                case 2: publishStoveState("Carico Pellet", true); break;
                case 3: publishStoveState("Fuoco Presente", true); break;
                case 4: publishStoveState("Lavoro", true); break;
                case 5: publishStoveState("Pulizia Braciere", true); break;
                case 6: publishStoveState("Pulizia Finale", false); break;
                case 7: publishStoveState("Standby", false); break;
                case 8: publishStoveState("Mancanza Pellet!", false); break;
                case 9: publishStoveState("Mancata Accensione!", false); break;
                case 10: publishStoveState("In Allarme!", false); break;
            }
            Serial.printf("Stato centralina %u\n", stoveState);
            break;
        case ambTempAddr:
            ambTemp = val;
            client.publish(ambtemp_topic, String(ambTemp).c_str(), true);
            Serial.print("T. Puffer. ");
            Serial.println(ambTemp);
            break;
        case tempSetAddr:
            tempSet = val;
            client.publish(tempset_topic, String(tempSet).c_str(), true);
            Serial.printf("T. set %d\n", tempSet);
            break;
        case fumesTempAddr:
            fumesTemp = (int16_t)val - 10;
            client.publish(fumetemp_topic, String(fumesTemp).c_str(), true);
            Serial.printf("T. fumes %d\n", (int)fumesTemp);
            break;
        case flamePowerAddr:
            if (stateFresh()) {
                char raw[64];
                snprintf(raw, sizeof(raw), "state=%u,addr=34,raw=%u", (unsigned)stoveState, (unsigned)val);
                client.publish(DBG_RAW, raw, false);
            }
            flamePower = (stoveState >= 1 && stoveState <= 5) ? val : 0;
            client.publish(flame_topic, String(flamePower).c_str(), true);
            Serial.printf("Fire %d\n", flamePower);
            break;
        case waterTempAddr:
            waterTemp = val;
            client.publish(watertemp_topic, String(waterTemp).c_str(), true);
            Serial.printf("T. water %d\n", waterTemp);
            break;
        case waterSetAddr:
            waterSet = (float)val - 5;
            client.publish(waterset_topic, String(waterSet).c_str(), true);
            Serial.printf("T. water set %d\n", waterSet);
            break;
        }
    }
}

void getStoveState() //Get detailed stove state
{
    const byte readByte = 0x00;
    StoveSerial.write(readByte);
    delay(1);
    StoveSerial.write(stoveStateAddr);
    digitalWrite(ENABLE_RX, LOW);
    delay(80);
    checkStoveReply();
}

void getAmbTemp() //Get room temperature
{
    const byte readByte = 0x00;
    StoveSerial.write(readByte);
    delay(1);
    StoveSerial.write(ambTempAddr);
    digitalWrite(ENABLE_RX, LOW);
    delay(80);
    checkStoveReply();
}

void getTempSet() //Get the thermostat setting
{
    const byte readByte = 0x20;
    StoveSerial.write(readByte);
    delay(1);
    StoveSerial.write(tempSetAddr);
    digitalWrite(ENABLE_RX, LOW);
    delay(60);
    checkStoveReply();
}

void getFumeTemp() //Get flue gas temperature
{
    const byte readByte = 0x00;
    StoveSerial.write(readByte);
    delay(1);
    StoveSerial.write(fumesTempAddr);
    digitalWrite(ENABLE_RX, LOW);
    delay(80);
    checkStoveReply();
}

void getFlamePower() //Get the flame power (0, 1, 2, 3, 4, 5)
{
    const byte readByte = 0x00;
    StoveSerial.write(readByte);
    delay(1);
    StoveSerial.write(flamePowerAddr);
    digitalWrite(ENABLE_RX, LOW);
    delay(80);
    checkStoveReply();
}

void getWaterTemp() //Get the temperature of the water (if you have an hydro heater)
{
    const byte readByte = 0x00;
    StoveSerial.write(readByte);
    delay(1);
    StoveSerial.write(waterTempAddr);
    digitalWrite(ENABLE_RX, LOW);
    delay(80);
    checkStoveReply();
}

void getWaterSet() //Get the temperature of the water (if you have an hydro heater)
{
    const byte readByte = 0x00;
    StoveSerial.write(readByte);
    delay(1);
    StoveSerial.write(waterSetAddr);
    digitalWrite(ENABLE_RX, LOW);
    delay(80);
    checkStoveReply();
}

void getStates() //Calls all the get…() functions
{
    getStoveState();
    delay(100);
    getAmbTemp();
    delay(100);
    getTempSet();
    delay(100);
    getFumeTemp();
    delay(100);
    getFlamePower();
    uint8_t powerSetValue;
    if (readPowerSet(powerSetValue)) client.publish(POWER_SET_TOPIC,String(powerSetValue).c_str(),true);
    if (hydro_mode == 1)
    {
        delay(100);
        getWaterTemp();
        delay(100);
        getWaterSet();
    }
}

void setup() {
    Serial.begin(115200);
    pinMode(ENABLE_RX, OUTPUT);
    digitalWrite(ENABLE_RX, HIGH); // opto-spia RX disabilitata a riposo
    pinMode(RESET_PIN, INPUT_PULLUP);
    checkWiFiProvisioningAtBoot();

    StoveSerial.begin(1200, SERIAL_MODE, RX_PIN, TX_PIN, false, 256);
    client.setServer(mqtt_server, mqtt_port);
    client.setCallback(callback);
    client.setBufferSize(1024); // prima della pubblicazione dei payload Discovery
    setup_wifi();
    lastPollMs = millis() - POLL_INTERVAL_MS; // prima lettura immediata
}

void loop() {
    serviceNetwork();
    if (otaBusy) { yield(); return; }
    const uint32_t now = millis();
    if ((uint32_t)(now - lastPollMs) >= POLL_INTERVAL_MS) {
        lastPollMs = now;
        getStates(); // letture seriali identiche all'originale; nessun comando alla stufa
    }
    if (client.connected() && !stateFresh()) {
        static uint32_t lastAvailabilityUpdate = 0;
        if ((uint32_t)(now - lastAvailabilityUpdate) > 5000UL) {
            lastAvailabilityUpdate = now;
            client.publish(pong_topic, "Disconnesso", true);
        }
    }
    serviceScan();
    yield();
}