// ESP8266 (NodeMCU / Wemos D1 mini) ควบคุม LED ผ่าน WiFi + Supabase
// ทำงานเหมือนเวอร์ชัน ESP32:
// - ทุก 1 วินาที: อ่านคำสั่งล่าสุดจากตาราง led_commands
// - ถ้ามีคำสั่งใหม่: เปิด/ปิด LED แล้วรายงานสถานะผ่าน rpc/device_report
// - ทุก 10 วินาที: ส่ง heartbeat ให้หน้าเว็บรู้ว่าบอร์ดออนไลน์
// ตั้งค่า WiFi / Supabase ในไฟล์ secrets.h (คัดลอกจาก secrets.example.h)

#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include "secrets.h"

#ifndef LED_PIN
#define LED_PIN LED_BUILTIN    // NodeMCU / D1 mini: LED สีน้ำเงินบนโมดูล = GPIO2 (D4)
#endif
#define LED_ACTIVE_LOW 1       // LED บน ESP8266 ติดเมื่อขาเป็น LOW

const unsigned long POLL_MS = 1000;
const unsigned long BEAT_MS = 10000;

BearSSL::WiFiClientSecure tls;
HTTPClient http;
long lastId = -1;
bool ledOn = false;
unsigned long lastPoll = 0, lastBeat = 0;

void writeLed(bool on) { digitalWrite(LED_PIN, (on ^ LED_ACTIVE_LOW) ? HIGH : LOW); }

int request(const char *method, const String &path, const String &body, String &out) {
  if (!http.begin(tls, String(SUPABASE_URL) + path)) { out = "begin failed"; return -1; }
  http.addHeader("apikey", SUPABASE_KEY);
  http.addHeader("Content-Type", "application/json");
  unsigned long t = millis();
  int code = http.sendRequest(method, body);
  if (code == 204) out = "";                 // ไม่มี body: ห้าม getString() ไม่งั้นรอจน timeout 5 วินาที
  else out = code > 0 ? http.getString() : http.errorToString(code);
  http.end();
  t = millis() - t;
  if (t > 700) Serial.printf("slow %s %lums\n", method, t);   // ช้าผิดปกติ (เช่น ต้อง handshake TLS ใหม่)
  return code;
}

// อ่านคำสั่งล่าสุด ได้ผลแบบ [{"id":12,"state":true}]
bool fetchLatest(long &id, bool &state) {
  String res;
  int code = request("GET", "/rest/v1/led_commands?select=id,state&order=id.desc&limit=1", "", res);
  if (code != 200) {
    Serial.printf("poll error %d: %s\n", code, res.c_str());
    return false;
  }
  int i = res.indexOf("\"id\":");
  if (i < 0) { id = 0; state = false; return true; }
  id = res.substring(i + 5).toInt();
  state = res.indexOf("\"state\":true") >= 0;
  return true;
}

void report() {
  String body = String("{\"p_is_on\":") + (ledOn ? "true" : "false") +
                ",\"p_command_id\":" + (lastId > 0 ? String(lastId) : "null") +
                ",\"p_ip\":\"" + WiFi.localIP().toString() + "\"" +
                ",\"p_rssi\":" + WiFi.RSSI() + "}";
  String res;
  int code = request("POST", "/rest/v1/rpc/device_report", body, res);
  if (code != 200 && code != 204) Serial.printf("report error %d: %s\n", code, res.c_str());
  lastBeat = millis();
}

void setLed(bool on) {
  ledOn = on;
  writeLed(on);
  Serial.println(on ? "LED:ON" : "LED:OFF");
}

void connectWiFi() {
  Serial.printf("connecting WiFi \"%s\"", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED) {
    writeLed(!ledOn && (millis() / 250) % 2);   // กะพริบระหว่างต่อ WiFi
    delay(250);
    if (millis() % 1000 < 250) Serial.printf(" [%lus st=%d]", millis() / 1000, WiFi.status());
    if (millis() - t0 > 20000) {
      Serial.println(" retry");
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASS);
      t0 = millis();
    }
  }
  writeLed(ledOn);
  Serial.printf("\nWiFi OK  IP=%s  RSSI=%d dBm  BSSID=%s ch%d\n", WiFi.localIP().toString().c_str(),
                WiFi.RSSI(), WiFi.BSSIDstr().c_str(), WiFi.channel());
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  writeLed(false);
  delay(300);
  Serial.printf("\nboot  MAC=%s\n", WiFi.macAddress().c_str());
  connectWiFi();

  tls.setInsecure();              // เดโม: ไม่ตรวจใบรับรอง TLS (ข้อมูลยังเข้ารหัสอยู่)
  tls.setBufferSizes(16384, 512); // รับ 16KB (TLS record เต็มขนาด) ส่ง 512B
  http.setReuse(true);            // ใช้การเชื่อมต่อ HTTPS เดิมซ้ำ
  http.setTimeout(8000);

  long id; bool state;
  if (fetchLatest(id, state)) {   // คืนสถานะล่าสุดหลังรีบูต
    lastId = id;
    setLed(id > 0 && state);
  }
  report();
  Serial.printf("ready, free heap=%u\n", ESP.getFreeHeap());
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) { connectWiFi(); return; }

  if (millis() - lastPoll >= POLL_MS) {
    lastPoll = millis();
    long id; bool state;
    if (fetchLatest(id, state) && id > lastId) {
      Serial.printf("command #%ld -> %s\n", id, state ? "ON" : "OFF");
      lastId = id;
      setLed(state);
      report();
    }
  }
  if (millis() - lastBeat >= BEAT_MS) report();
}
