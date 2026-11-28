# ควบคุม LED Arduino Uno ผ่าน GitHub Pages + Supabase

ทดลองเปิด/ปิด LED (ขา 13 หรือไฟ "L" บนบอร์ด) จากหน้าเว็บบน GitHub Pages และบันทึกคำสั่งกับสถานะลง Supabase

## การทำงาน

```
มือถือ / คอมเครื่องไหนก็ได้ ──กด เปิด/ปิด──▶ Supabase (ตาราง led_commands)
                                                │ Realtime
                                                ▼
คอมที่เสียบ Arduino (เปิดหน้าเว็บใน Chrome/Edge + เชื่อม USB ด้วย Web Serial)
        │ ส่ง "1" / "0"                ▲ บอร์ดตอบ "LED:ON" / "LED:OFF"
        ▼                              │
   Arduino Uno ────────────────────────┘ ──▶ อัปเดต led_state ──▶ ทุกหน้าจอเห็นสถานะจริง
```

Arduino Uno ต่อ WiFi เองไม่ได้ จึงให้หน้าเว็บที่เปิดบนคอมเครื่องที่เสียบ USB เป็นตัวกลาง โดยไม่ต้องลงโปรแกรมเพิ่ม

## ไฟล์

| ไฟล์ | หน้าที่ |
|---|---|
| `index.html` | หน้าเว็บ (GitHub Pages) |
| `arduino/led_control/led_control.ino` | โค้ดบอร์ด รับคำสั่ง `1`/`0`/`T`/`?` ที่ 9600 baud |
| `supabase/migrations/…_led_control.sql` | สร้างตาราง `led_commands`, `led_state`, RLS และ Realtime |

## วิธีใช้

1. เสียบ Arduino Uno แล้วปิด Serial Monitor ของ Arduino IDE (พอร์ตใช้ได้ทีละโปรแกรม)
2. เปิดหน้าเว็บใน Chrome หรือ Edge แล้วกด **เชื่อมต่อ Arduino ผ่าน USB** เลือก "Arduino Uno"
3. กด **เปิด** / **ปิด** หรือเปิดหน้าเดียวกันบนมือถือแล้วกด ไฟบนบอร์ดจะเปลี่ยนตาม

## คำสั่ง CLI ที่ใช้

```powershell
# Supabase (สร้างตาราง)
npx supabase db query --remote=<project-ref> -f supabase/migrations/20261128000000_led_control.sql

# Arduino (ใช้ arduino-cli ที่มากับ Arduino IDE)
arduino-cli compile --fqbn arduino:avr:uno arduino/led_control
arduino-cli upload -p COM22 --fqbn arduino:avr:uno arduino/led_control

# GitHub
gh repo create arduino-led-supabase --public --source . --push
gh api repos/<owner>/arduino-led-supabase/pages -X POST -f "source[branch]=main" -f "source[path]=/"
```

## หมายเหตุความปลอดภัย

หน้าเว็บนี้เป็นเดโม คีย์ `sb_publishable_…` เปิดเผยได้ แต่ RLS เปิดให้ทุกคนที่มีลิงก์สั่งเปิด/ปิดและอ่านบันทึกได้
ถ้าจะใช้จริงควรเพิ่มการล็อกอิน (Supabase Auth) แล้วจำกัด policy ให้เฉพาะผู้ใช้ที่ล็อกอิน
