// ESP32 ควบคุม LED ผ่าน WiFi + Supabase
// - ทุก 1 วินาที: อ่านคำสั่งล่าสุดจากตาราง led_commands
// - ถ้ามีคำสั่งใหม่: เปิด/ปิด LED แล้วรายงานสถานะผ่าน rpc/device_report
// - ทุก 10 วินาที: ส่ง heartbeat ให้หน้าเว็บรู้ว่าบอร์ดออนไลน์
// ตั้งค่า WiFi / Supabase ในไฟล์ secrets.h (คัดลอกจาก secrets.example.h)

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "secrets.h"

#ifndef LED_PIN
#define LED_PIN 2            // ESP32 DevKit: LED สีน้ำเงินบนบอร์ดอยู่ที่ GPIO2
#endif

const unsigned long POLL_MS = 1000;
const unsigned long BEAT_MS = 10000;

WiFiClientSecure tls;
HTTPClient http;
long lastId = -1;            // id คำสั่งล่าสุดที่ทำไปแล้ว
bool ledOn = false;
unsigned long lastPoll = 0, lastBeat = 0;

int request(const char *method, const String &path, const String &body, String &out) {
  http.begin(tls, String(SUPABASE_URL) + path);
  http.addHeader("apikey", SUPABASE_KEY);
  http.addHeader("Content-Type", "application/json");
  int code = http.sendRequest(method, body);
  if (code == 204) out = "";                 // ไม่มี body: ห้าม getString() ไม่งั้นรอจน timeout
  else out = code > 0 ? http.getString() : http.errorToString(code);
  http.end();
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
  if (i < 0) { id = 0; state = false; return true; }    // ยังไม่มีคำสั่ง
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
  digitalWrite(LED_PIN, on ? HIGH : LOW);
  Serial.println(on ? "LED:ON" : "LED:OFF");
}

void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED)
    Serial.printf("\nWiFi disconnected, reason=%d\n", info.wifi_sta_disconnected.reason);
}

void connectWiFi() {
  Serial.printf("connecting WiFi \"%s\"", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);          // เครือข่ายที่มีหลาย AP ชื่อเดียวกัน:
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);      // สแกนทุกช่องแล้วเลือก AP ที่สัญญาณแรงสุด
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED) {
    digitalWrite(LED_PIN, !digitalRead(LED_PIN));      // กะพริบระหว่างต่อ WiFi
    delay(250);
    if (millis() % 1000 < 250) Serial.printf(" [%lus st=%d]", millis() / 1000, WiFi.status());
    if (millis() - t0 > 20000) {                       // ต่อไม่ได้ใน 20 วินาที ลองใหม่
      Serial.printf("\nstatus=%d, retry\n", WiFi.status());
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASS);
      t0 = millis();
    }
  }
  digitalWrite(LED_PIN, ledOn ? HIGH : LOW);
  Serial.printf("\nWiFi OK  IP=%s  RSSI=%d dBm\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  delay(500);
  Serial.println("\nboot");
  WiFi.onEvent(onWiFiEvent);
  connectWiFi();

  tls.setInsecure();        // เดโม: ไม่ตรวจใบรับรอง TLS (ข้อมูลยังเข้ารหัสอยู่)
  http.setReuse(true);      // ใช้การเชื่อมต่อ HTTPS เดิมซ้ำ ไม่ต้อง handshake ทุกวินาที

  long id; bool state;
  if (fetchLatest(id, state)) {   // คืนสถานะล่าสุดหลังรีบูต
    lastId = id;
    setLed(id > 0 && state);
  }
  report();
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
