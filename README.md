# EcoHub: aqlli ekologik stansiya

ESP32 asosidagi IoT loyiha: aqlli konteyner, atrof-muhit monitoringi va dinamik yoritish.

## Imkoniyatlari
- Qo'l yaqinlashganda qopqoqni ochadi
- Konteyner 80% to'lganda ogohlantiradi
- Harorat, namlik, chang va gaz darajasini kuzatadi
- Yorug'lik va harakatga qarab chiroqni boshqaradi
- Xavf paytida qizil signal beradi

## Qurilmalar
ESP32, 2 ta HC-SR04, DHT22, PIR, LDR moduli, servomotor, RGB LED, 3×220 Ω, 2 ta potensiometr (simulyatsiyada chang va gaz datchiklari o'rnida).

## Kutubxonalar
DHT sensor library, ESP32Servo, PubSubClient

## Ishga tushirish
EcoHub.ino kodini Cirkit Designer'ga joylang, kutubxonalarni qo'shing va Serial monitorni 115200 tezlikda oching.

MQTT uchun USE_WIFI = true qilib, Wi-Fi ma'lumotlarini kiriting.
