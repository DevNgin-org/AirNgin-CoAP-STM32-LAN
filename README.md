# AirNgin-CoAP-STM32-LAN

[ESP32 CoAP](https://github.com/DevNgin-org/AirNgin-CoAP) · [ESP32 MQTT](https://github.com/DevNgin-org/AirNgin-Arduino) · [STM32 MQTT LAN](https://github.com/DevNgin-org/AirNginSTM32LAN) · [ESP8266 MQTT](https://github.com/DevNgin-org/AirNgin-ESP8266-Arduino) · [ESP-IDF MQTT](https://github.com/DevNgin-org/airngin-esp-idf-sdk) · [Simulator](https://github.com/DevNgin-org/AirNgin-Hardware-Simulator) · [ESP-IDF CoAP](https://github.com/DevNgin-org/AirNgin-CoAP/tree/ports/esp-idf)

## اتصال مستقیم شبکه

نمونهٔ آزمایشی برای NUCLEO-F429ZI و شیلد W5100 یا W5500 است. خود STM32 ارتباط امن DTLS-PSK را برقرار می‌کند. به ESP32 یا نرم‌افزار واسط در شبکه نیاز ندارید. فعلاً برای ATmega ارائه نشده است.

1. در Arduino IDE بستهٔ STM32 MCU based boards را نصب کنید. برد Nucleo-144 و مدل F429ZI را انتخاب کنید.
2. کتابخانه‌های Ethernet نسخهٔ ۲٫۰٫۲ و ArduinoJson نسخهٔ ۷ را نصب کنید. فایل ZIP این مخزن را از Add .ZIP Library نصب کنید.
3. شیلد را روی رابط آردوینو قرار دهید. SPI، انتخاب تراشه روی D10 و غیرفعال بودن SD روی D4 را بررسی کنید. کابل را به شیلد بزنید. سوکت شبکهٔ روی برد اصلی در این مثال استفاده نمی‌شود.
4. در پنل تولیدکننده برای یک رلهٔ مستقیم با فرمان ch1 یک سریال CoAP بگیرید. رمزگذاری اضافهٔ لایهٔ دوم را برای این مثال خاموش بگذارید. در [کنسول](https://console.airngin.com/dashboard) به مکان و اتاق اضافه کنید و شناسه و کلید همان سریال را دریافت کنید.
5. از File → Examples → AirNgin-CoAP-STM32-LAN → LanRelay یک نسخهٔ خصوصی بگیرید. آدرس IPv4 درگاه، پورت UDP، سریال، شناسه و کلید را وارد کنید. برای هر برد MAC یکتا بگذارید. فایل تنظیم‌شده را منتشر نکنید.
6. مانیتور سریال را روی ۱۱۵۲۰۰ بگذارید. پس از دریافت IP از DHCP نام شیلد را ببینید. از اپ روشن و خاموش کنید و LED و گزارش وضعیت را بررسی کنید. پیام queued صرفاً ورود به صف محلی است.

## Direct Ethernet quick start

Pilot targeting NUCLEO-F429ZI with an external W5100 or W5500 shield. The MCU handles DTLS 1.2 PSK and polls CoAP commands every two seconds over UDP. The same sketch uses Ethernet's automatic chip detection. No Wi-Fi companion, software relay or onboard PHY is used. Requires STM32F4 hardware RNG with a working 48 MHz clock. ATmega is outside this build.

1. Install STM32duino, Ethernet 2.0.2 and ArduinoJson 7. Install this repository as an Arduino library ZIP and select Nucleo-144 F429ZI.
2. Connect shield SPI, CS D10, SD deselect D4, Ethernet cable and DHCP. Assign a unique MAC.
3. Register a direct CoAP relay with ch1 on/off and no additional payload encryption. Add it to a room in Console. Save its individual identity and PSK securely.
4. Open [LanRelay](examples/LanRelay) and in a private copy set gateway IPv4, UDP port, serial (14 characters), identity (16 characters) and PSK (64 hex characters). Keep credentials out of Git.
5. Upload and check at 115200 baud. Verify the chip label and LED feedback. The sketch reports on changes and every 30 seconds. A queued log alone is not delivery confirmation.

### Verification and third-party code

Cross-compiled with PlatformIO ststm32, Arduino framework, NUCLEO-F429ZI, Ethernet 2.0.2 and ArduinoJson 7.3.2. Neither physical shield nor a live STM32 handshake has been verified. This is a pilot.

The library includes a client-only subset of [Mbed TLS 3.6.8](https://github.com/Mbed-TLS/mbedtls/tree/mbedtls-3.6.8) in src/mbedtls, src/psa and src/tls, under the [upstream license](LICENSE-MbedTLS). The custom mbedtls_config.h enables PSK with AES-128-GCM and DTLS replay checks. Avoid linking a second implementation of Mbed TLS in the same sketch.

## [Try it yourself](examples/TimedRelay)

Send ch1=on and watch for off after 10 seconds. Another on restarts the timer. The LED follows the local loop even when the gateway is unavailable. Blocking network calls can delay the timer. Use an unloaded LED for this demo.
