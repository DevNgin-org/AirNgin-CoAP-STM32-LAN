// Send ch1=on and watch for off after 10 seconds. Another on restarts the timer. The LED follows the local loop even when the gateway is unavailable. Blocking network calls can delay the timer. Use an unloaded LED for this demo.
#include <SPI.h>
#include <Ethernet.h>
#include <ArduinoJson.h>
#include <AirNgin-CoAP-STM32-LAN.h>

// Supply your own settings in a private copy. Use a unique MAC per board.
byte mac[] = {0x02,0x00,0x00,0x00,0x00,0x01};
IPAddress gateway(0,0,0,0);
const char *identity="", *psk="", *serialNumber="";
const uint16_t port=5684;
AirNginCoapLan client;
bool state=false, report=true, configured=false;
uint32_t startedAt;
uint32_t lastReport=0;

bool applyCommand(const char* body) {
  JsonDocument envelope, decoded;
  if (deserializeJson(envelope,body)) return false;
  JsonVariantConst root=envelope.as<JsonVariantConst>();
  if (!root["deviceSerial"].isNull() && root["deviceSerial"]!=serialNumber) return false;
  JsonVariantConst item=root["data"].isNull()?root:root["data"];
  if (item.is<const char*>()) {
    if (deserializeJson(decoded,item.as<const char*>())) return false;
    item=decoded.as<JsonVariantConst>();
  }
  if (item.is<JsonArrayConst>()) {
    if (item.size()!=1) return false;
    item=item[0];
  }
  if (item["key"]!="ch1" || (item["value"]!="on" && item["value"]!="off")) return false;
  state=item["value"]=="on";
  startedAt = millis();
  digitalWrite(LED_BUILTIN,state?HIGH:LOW);
  report=true;
  return true;
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_BUILTIN,OUTPUT);
  digitalWrite(LED_BUILTIN,LOW);
  pinMode(D4,OUTPUT);
  digitalWrite(D4,HIGH); // disable shield SD
  Ethernet.init(D10);
  if (strlen(serialNumber)!=14 || !*identity || !*psk || !uint32_t(gateway)) {
    Serial.println("Set gateway, serial, identity and PSK");
    return;
  }
  while (!Ethernet.begin(mac)) {
    Serial.println("Check Ethernet shield, cable and DHCP");
    delay(5000);
  }
  Serial.println(Ethernet.hardwareStatus()==EthernetW5100?"W5100":Ethernet.hardwareStatus()==EthernetW5500?"W5500":"Other Ethernet shield");
  configured=client.begin(gateway,port,identity,psk,applyCommand);
  if (!configured) Serial.println("Check DTLS settings and RNG clock");
}
void loop() {
  if (state && uint32_t(millis() - startedAt) >= 10000UL) {
    state = false;
    digitalWrite(LED_BUILTIN, LOW);
    report = true;
  }
  if (!configured) return;
  Ethernet.maintain();
  client.loop();
  if (!client.ready()) report=true;
  else if ((report || millis()-lastReport>=30000) &&
           client.publish(state ? R"([{"key":"ch1","value":"on"}])" : R"([{"key":"ch1","value":"off"}])")) {
    lastReport=millis();
    report=false;
    Serial.println(state?"queued ch1 on":"queued ch1 off");
  }
}
