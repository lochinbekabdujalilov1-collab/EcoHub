/*
  EcoHub: aqlli konteyner + atrof-muhit monitoringi + dinamik yoritish
  Plata: ESP32
  Kutubxonalar: DHT sensor library, ESP32Servo, PubSubClient
  Simulyatsiyada PMS5003 va MQ-135 o'rniga potensiometr ishlatiladi.
*/
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <ESP32Servo.h>

// ---------- Sozlamalar ----------
const bool USE_WIFI = false;            // MQTT sinash uchun true qiling
const char* WIFI_SSID = "WIFI_NOMI";
const char* WIFI_PASS = "WIFI_PAROLI";
const char* MQTT_HOST = "broker.hivemq.com";

// ---------- Pinlar ----------
const int PIN_DUST = 34, PIN_GAS = 35, PIN_LDR = 32;
const int PIN_DHT = 4, PIN_PIR = 27, PIN_SERVO = 13;
const int TRIG_HAND = 5, ECHO_HAND = 18;
const int TRIG_LEVEL = 19, ECHO_LEVEL = 21;
const int PIN_R = 25, PIN_G = 26, PIN_B = 33;

// ---------- Chegaralar ----------
const float BIN_HEIGHT = 30.0;          // konteyner chuqurligi, sm
const int   FULL_PERCENT = 80;
const float HAND_CM = 15.0;
const int   DUST_LIMIT = 2000;          // ADC 0..4095
const int   GAS_LIMIT = 2000;
const int   DARK_LIMIT = 1500;
const bool  LDR_HIGH_IS_DARK = true;    // modul teskari ishlasa false
const float FIRE_TEMP = 50.0;
const float FIRE_RISE = 5.0;            // 2.5 soniyada keskin oshish

DHT dht(PIN_DHT, DHT22);
Servo lid;
WiFiClient net;
PubSubClient mqtt(net);

float temp = NAN, hum = NAN, prevTemp = NAN;
int dust = 0, gas = 0, level = 0;
bool dark = false, fire = false, badAir = false, full = false, lidOpen = false;
unsigned long lidTime = 0, motionTime = 0, sensorTime = 0, mqttTry = 0;
bool motionSeen = false;

float distanceCm(int trig, int echo) {
  digitalWrite(trig, LOW);
  delayMicroseconds(2);
  digitalWrite(trig, HIGH);
  delayMicroseconds(10);
  digitalWrite(trig, LOW);
  long t = pulseIn(echo, HIGH, 30000);
  return t == 0 ? -1 : t * 0.0343 / 2;
}

void setColor(int r, int g, int b) {    // umumiy katodli RGB LED
  analogWrite(PIN_R, r);
  analogWrite(PIN_G, g);
  analogWrite(PIN_B, b);
}

void send(const char* topic, const String& value) {
  if (mqtt.connected()) mqtt.publish(topic, value.c_str());
}

void connectionLoop() {
  if (!USE_WIFI || WiFi.status() != WL_CONNECTED) return;
  if (!mqtt.connected() && millis() - mqttTry > 5000) {
    mqttTry = millis();
    String id = "ecohub-" + String((uint32_t)ESP.getEfuseMac(), HEX);
    mqtt.connect(id.c_str());
  }
  mqtt.loop();
}

void containerLoop() {
  float hand = distanceCm(TRIG_HAND, ECHO_HAND);
  if (hand > 0 && hand < HAND_CM) {
    if (!lidOpen) lid.write(90);
    lidOpen = true;
    lidTime = millis();
  } else if (lidOpen && millis() - lidTime > 3000) {
    lid.write(0);
    lidOpen = false;
  }
}

void readSensors() {
  dust = analogRead(PIN_DUST);
  gas = analogRead(PIN_GAS);
  int light = analogRead(PIN_LDR);
  dark = LDR_HIGH_IS_DARK ? light > DARK_LIMIT : light < DARK_LIMIT;
  badAir = dust > DUST_LIMIT || gas > GAS_LIMIT;

  temp = dht.readTemperature();
  hum = dht.readHumidity();
  if (!isnan(temp)) {
    bool jump = !isnan(prevTemp) && temp - prevTemp >= FIRE_RISE;
    if (jump || temp >= FIRE_TEMP) fire = true;
    else if (temp < FIRE_TEMP - 5) fire = false;
    prevTemp = temp;
  }

  if (!lidOpen) {                       // qopqoq yopiq paytda o'lchaymiz
    float d = distanceCm(TRIG_LEVEL, ECHO_LEVEL);
    if (d >= 0) {
      level = constrain((int)((BIN_HEIGHT - d) / BIN_HEIGHT * 100), 0, 100);
      bool nowFull = level >= FULL_PERCENT;
      if (nowFull && !full) send("ecohub/alert", "Konteyner to'ldi");
      full = nowFull;
    }
  }

  Serial.printf("T=%.1f C  H=%.1f %%  Chang=%d  Gaz=%d  To'lish=%d%%  %s%s%s\n",
                temp, hum, dust, gas, level,
                full ? "[TO'LDI] " : "",
                badAir ? "[HAVO IFLOS] " : "",
                fire ? "[YONG'IN XAVFI]" : "");

  send("ecohub/temp", String(temp, 1));
  send("ecohub/hum", String(hum, 1));
  send("ecohub/dust", String(dust));
  send("ecohub/gas", String(gas));
  send("ecohub/level", String(level));
  send("ecohub/status", fire ? "YONGIN" : badAir ? "IFLOS" : "NORMAL");
}

void lightLoop() {
  if (digitalRead(PIN_PIR) == HIGH) {
    motionSeen = true;
    motionTime = millis();
  }
  if (fire || badAir) {                 // qizil miltillash
    bool on = (millis() / 400) % 2;
    setColor(on ? 255 : 0, 0, 0);
  } else if (!dark) {
    setColor(0, 0, 0);
  } else {
    bool active = motionSeen && millis() - motionTime < 5000;
    int v = active ? 255 : 77;          // 100% yoki 30%
    setColor(v, v, v);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_PIR, INPUT);
  pinMode(TRIG_HAND, OUTPUT);
  pinMode(ECHO_HAND, INPUT);
  pinMode(TRIG_LEVEL, OUTPUT);
  pinMode(ECHO_LEVEL, INPUT);
  pinMode(PIN_R, OUTPUT);
  pinMode(PIN_G, OUTPUT);
  pinMode(PIN_B, OUTPUT);
  dht.begin();
  lid.attach(PIN_SERVO);
  lid.write(0);
  if (USE_WIFI) {
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    mqtt.setServer(MQTT_HOST, 1883);
  }
  Serial.println("EcoHub ishga tushdi");
}

void loop() {
  connectionLoop();
  containerLoop();
  if (millis() - sensorTime >= 2500) {
    sensorTime = millis();
    readSensors();
  }
  lightLoop();
  delay(50);
}
