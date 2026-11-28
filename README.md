# ควบคุม LED ESP32 ผ่าน WiFi (GitHub Pages + Supabase)

เปิด/ปิด LED บนบอร์ด ESP32 (GPIO2) จากหน้าเว็บบน GitHub Pages สั่งจากมือถือหรือคอมเครื่องไหนก็ได้ ทุกคำสั่งและสถานะถูกบันทึกใน Supabase

## การทำงาน

```
หน้าเว็บ (GitHub Pages) ──กด เปิด/ปิด──▶ Supabase: led_commands
        ▲                                     │
        │ Realtime                            │ ESP32 อ่านคำสั่งล่าสุดทุก 1 วินาที (HTTPS)
        │                                     ▼
Supabase: led_state ◀──rpc/device_report── ESP32 ──▶ LED
        (สถานะจริง + heartbeat ทุก 10 วินาที: IP, สัญญาณ WiFi)
```

- รีบูตบอร์ดแล้ว LED กลับไปเป็นสถานะตามคำสั่งล่าสุด
- ถ้าบอร์ดออฟไลน์ คำสั่งยังถูกบันทึก และบอร์ดจะทำคำสั่งล่าสุดเมื่อกลับมาออนไลน์

## ไฟล์

| ไฟล์ | หน้าที่ |
|---|---|
| `index.html` | หน้าเว็บ (GitHub Pages) |
| `esp32/led_wifi/led_wifi.ino` | โค้ด ESP32 |
| `esp32/led_wifi/secrets.example.h` | ตัวอย่างไฟล์ตั้งค่า WiFi/Supabase คัดลอกเป็น `secrets.h` (ไม่ถูกส่งขึ้น GitHub) |
| `supabase/migrations/*.sql` | ตาราง `led_commands`, `led_state`, ฟังก์ชัน `device_report`, RLS, Realtime |
| `arduino/led_control/` | เวอร์ชันแรก: Arduino Uno ผ่าน USB (Web Serial) |

## ตั้งค่าและอัปโหลดลง ESP32

1. คัดลอก `esp32/led_wifi/secrets.example.h` เป็น `secrets.h` แล้วใส่ชื่อ WiFi รหัส และ publishable key (ESP32 ใช้ได้เฉพาะ WiFi 2.4 GHz)
2. คอมไพล์และอัปโหลด

```powershell
arduino-cli compile --fqbn esp32:esp32:esp32 esp32/led_wifi
arduino-cli upload  -p COM7 --fqbn esp32:esp32:esp32 esp32/led_wifi
arduino-cli monitor -p COM7 -c baudrate=115200     # ดู log
```

ระหว่างต่อ WiFi ไฟจะกะพริบ เมื่อต่อสำเร็จหน้าเว็บจะขึ้น "ESP32: ออนไลน์"

## คำสั่ง CLI อื่น ๆ

```powershell
npx supabase db query --remote=<project-ref> -f supabase/migrations/<ไฟล์>.sql
gh repo create arduino-led-supabase --public --source . --push
gh api repos/<owner>/arduino-led-supabase/pages -X POST -f "source[branch]=main" -f "source[path]=/"
```

## หมายเหตุความปลอดภัย

นี่เป็นเดโม: ใครมีลิงก์ก็สั่งเปิด/ปิดได้ และ ESP32 ใช้ `setInsecure()` (เข้ารหัสแต่ไม่ตรวจใบรับรอง)
ถ้าจะใช้จริงควรเพิ่ม Supabase Auth, จำกัด policy และใส่ root CA ในบอร์ด
