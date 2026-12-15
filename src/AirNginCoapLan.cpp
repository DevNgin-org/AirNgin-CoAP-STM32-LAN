#include "AirNgin-CoAP-STM32-LAN.h"
#include <mbedtls/platform_util.h>
#if !defined(STM32F4xx) || !defined(RNG)
#error "This pilot requires STM32F4 with a hardware RNG and a 48 MHz RNG clock."
#endif

int AirNginCoapLan::randomBytes(void*,unsigned char* out,size_t count) {
  while(count) {
    uint32_t start=millis();
    while(!(RNG->SR & RNG_SR_DRDY)) if(millis()-start>50) return -1;
    if(RNG->SR & (RNG_SR_CECS | RNG_SR_SECS | RNG_SR_CEIS | RNG_SR_SEIS)) return -1;
    uint32_t word=RNG->DR;
    size_t take=count<4?count:4;
    memcpy(out,&word,take);
    out+=take;
    count-=take;
  }
  return 0;
}

int AirNginCoapLan::sendPacket(void* ptr,const unsigned char* buf,size_t len) {
  auto& c=*static_cast<AirNginCoapLan*>(ptr);
  if(!c.udp.beginPacket(c.remote,c.port) || c.udp.write(buf,len)!=len || !c.udp.endPacket()) return -1;
  return int(len);
}
int AirNginCoapLan::readPacket(void* ptr,unsigned char* buf,size_t len) {
  auto& c=*static_cast<AirNginCoapLan*>(ptr);
  int bytes=c.udp.parsePacket();
  if(bytes<=0 || size_t(bytes)>len || c.udp.remoteIP()!=c.remote || c.udp.remotePort()!=c.port)
    return MBEDTLS_ERR_SSL_WANT_READ;
  return c.udp.read(buf,bytes);
}

AirNginCoapLan::~AirNginCoapLan() {
  reset();
  mbedtls_ssl_config_free(&cfg);
}
void AirNginCoapLan::reset() {
  if(active) udp.stop();
  mbedtls_ssl_free(&ssl);
  active=connected=online=waitingAck=false;
  pending=0;
  started=millis();
  interval=5000;
}

bool AirNginCoapLan::begin(IPAddress gateway,uint16_t p,const char* identity,const char* hex,Apply fn) {
  reset();
  apply=nullptr;
  tagged=false;
  mbedtls_ssl_config_free(&cfg);
  mbedtls_ssl_config_init(&cfg);
  if(!uint32_t(gateway)||!p||!identity||strlen(identity)!=16||!fn||!hex||strlen(hex)!=64||
     strspn(hex,"0123456789ABCDEFabcdef")!=64) return false;
  __HAL_RCC_RNG_CLK_ENABLE();
  RNG->CR|=RNG_CR_RNGEN;
  if(randomBytes(nullptr,reinterpret_cast<unsigned char*>(&mid),2)) return false;
  if(mbedtls_ssl_config_defaults(&cfg,MBEDTLS_SSL_IS_CLIENT,MBEDTLS_SSL_TRANSPORT_DATAGRAM,MBEDTLS_SSL_PRESET_DEFAULT)) return false;
  static const int suites[]={MBEDTLS_TLS_PSK_WITH_AES_128_GCM_SHA256,0};
  mbedtls_ssl_conf_ciphersuites(&cfg,suites);
  mbedtls_ssl_conf_rng(&cfg,randomBytes,nullptr);
  uint8_t key[32];
  for(unsigned i=0;i<32;i++){
    char pair[]={hex[2*i],hex[2*i+1],0};
    key[i]=strtoul(pair,nullptr,16);
  }
  int result=mbedtls_ssl_conf_psk(&cfg,key,32,(const unsigned char*)identity,16);
  mbedtls_platform_zeroize(key,sizeof key);
  if(result) return false;
  remote=gateway;
  port=p;
  apply=fn;
  interval=0;
  return true;
}

// One confirmable request at a time; retries reuse its message ID and token.
void AirNginCoapLan::queue(const char* path,const uint8_t* body,size_t n) {
  ++mid;
  tx[0]=0x41; tx[1]=body?2:1;
  tx[2]=mid>>8; tx[3]=mid; tx[4]=1+mid%255;
  size_t len=strlen(path);
  tx[5]=0xb0|len;
  memcpy(tx+6,path,len);
  pending=6+len;
  if(body) {
    tx[pending++]=255;
    memcpy(tx+pending,body,n);
    pending+=n;
  }
  attempts=0;
}

bool AirNginCoapLan::publish(const char* json) {
  if(!online||pending||waitingAck||!json||!*json||strlen(json)>1024) return false;
  uint8_t body[1025]={0};
  size_t n=strlen(json);
  memcpy(body+1,json,n);
  queue("submit",body,n+1);
  return true;
}
void AirNginCoapLan::receive(size_t n) {
  if(n<5 || !pending || rx[0]!=0x61 || memcmp(rx+2,tx+2,3)) return;
  if(rx[1]!=(tx[1]==1?69:68)){reset();return;}
  pending=0;
  if(tx[1]!=1) return;
  online=true;
  poll=millis();
  if(n<=15 || rx[5]!=0x48 || rx[14]!=255 || memchr(rx+15,0,n-15)) return;
  rx[n]=0;
  if(!tagged || memcmp(tag,rx+6,8)){
    if(!apply((const char*)rx+15)) return;
    memcpy(tag,rx+6,8);
    tagged=true;
  }
  waitingAck=true;
}

void AirNginCoapLan::loop() {
  if(!apply) return;
  if(!active) {
    if(millis()-started<interval) return;
    uint16_t local;
    mbedtls_ssl_init(&ssl);
    if(randomBytes(nullptr,(unsigned char*)&local,2) || mbedtls_ssl_setup(&ssl,&cfg) ||
       !udp.begin(49152+(local&16383))){reset();return;}
    active=true;
    started=millis();
    mbedtls_ssl_set_mtu(&ssl,1200);
    mbedtls_ssl_set_bio(&ssl,this,sendPacket,readPacket,nullptr);
    mbedtls_ssl_set_timer_cb(&ssl,this,[](void* p,uint32_t i,uint32_t f){
      auto& c=*static_cast<AirNginCoapLan*>(p);
      c.timer=millis(); c.intermediate=i; c.finalMs=f;
    },[](void* p){
      auto& c=*static_cast<AirNginCoapLan*>(p);
      uint32_t age=millis()-c.timer;
      return !c.finalMs?-1:age>=c.finalMs?2:age>=c.intermediate?1:0;
    });
  }
  if(!connected) {
    if(millis()-started>30000){reset();return;}
    int status=mbedtls_ssl_handshake(&ssl);
    if(status==MBEDTLS_ERR_SSL_WANT_READ||status==MBEDTLS_ERR_SSL_WANT_WRITE) return;
    if(status){reset();return;}
    connected=true;
  }
  int n=mbedtls_ssl_read(&ssl,rx,sizeof(rx)-1);
  if(n>0) receive(size_t(n));
  else if(n!=MBEDTLS_ERR_SSL_WANT_READ&&n!=MBEDTLS_ERR_SSL_WANT_WRITE){reset();return;}
  if(!connected) return;
  if(!pending && waitingAck){waitingAck=false;queue("ack",tag,8);}
  if(!pending && (!online || millis()-poll>=2000)) queue("commands",nullptr,0);
  if(pending && (!attempts || millis()-sent>=(2000UL<<(attempts-1)))){
    if(attempts>=5 || mbedtls_ssl_write(&ssl,tx,pending)!=int(pending)){reset();return;}
    ++attempts;
    sent=millis();
  }
}
