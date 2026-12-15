#pragma once
#include <mbedtls/ssl.h>
#include <Arduino.h>
#include <Ethernet.h>

class AirNginCoapLan {
 public:
  using Apply = bool (*)(const char*);
  AirNginCoapLan() = default;
  AirNginCoapLan(const AirNginCoapLan&)=delete;
  AirNginCoapLan& operator=(const AirNginCoapLan&)=delete;
  ~AirNginCoapLan();
  bool begin(IPAddress gateway, uint16_t port, const char* identity, const char* hex, Apply fn);
  void loop();
  bool ready() const { return online; }
  bool publish(const char* json);
 private:
  EthernetUDP udp;
  IPAddress remote;
  uint16_t port=0, mid=0;
  Apply apply=nullptr;
  mbedtls_ssl_context ssl{};
  mbedtls_ssl_config cfg{};
  uint8_t tx[1100],rx[1100],tag[8];
  uint32_t started=0, interval=0, sent=0, poll=0, timer=0, intermediate=0, finalMs=0;
  size_t pending=0;
  bool active=false, connected=false, online=false, tagged=false, waitingAck=false;
  unsigned attempts=0;
  void reset();
  void queue(const char*,const uint8_t*,size_t);
  void receive(size_t);
  static int randomBytes(void*,unsigned char*,size_t);
  static int sendPacket(void*,const unsigned char*,size_t);
  static int readPacket(void*,unsigned char*,size_t);
};
