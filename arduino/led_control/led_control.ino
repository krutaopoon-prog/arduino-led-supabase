// ควบคุม LED บนบอร์ด Arduino Uno ผ่าน Serial (USB)
// คำสั่ง (ลงท้ายด้วย Enter / \n):
//   1 หรือ ON   -> เปิด LED
//   0 หรือ OFF  -> ปิด LED
//   T           -> สลับสถานะ
//   ?           -> ถามสถานะ
// บอร์ดตอบกลับ: LED:ON หรือ LED:OFF ทุกครั้ง

const int LED_PIN = LED_BUILTIN;   // ขา 13 (LED "L" บนบอร์ด)
char buf[17];
byte len = 0;

void report() {
  Serial.println(digitalRead(LED_PIN) == HIGH ? "LED:ON" : "LED:OFF");
}

void handle(char *cmd) {
  for (char *p = cmd; *p; p++) *p = toupper(*p);

  if (strcmp(cmd, "1") == 0 || strcmp(cmd, "ON") == 0) {
    digitalWrite(LED_PIN, HIGH);
  } else if (strcmp(cmd, "0") == 0 || strcmp(cmd, "OFF") == 0) {
    digitalWrite(LED_PIN, LOW);
  } else if (strcmp(cmd, "T") == 0) {
    digitalWrite(LED_PIN, !digitalRead(LED_PIN));
  } else if (strcmp(cmd, "?") != 0) {
    Serial.print("ERR:");
    Serial.println(cmd);
    return;
  }
  report();
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  Serial.begin(9600);
  Serial.println("READY");
  report();
}

void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (len > 0) {
        buf[len] = '\0';
        handle(buf);
        len = 0;
      }
    } else if (len < sizeof(buf) - 1) {
      buf[len++] = c;
    }
  }
}
