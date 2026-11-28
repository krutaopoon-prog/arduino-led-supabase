-- รองรับ ESP32 ต่อ WiFi เข้า Supabase โดยตรง

alter table public.led_state add column if not exists device_seen_at timestamptz;
alter table public.led_state add column if not exists device_ip      text;
alter table public.led_state add column if not exists device_rssi    int;

-- ESP32 เรียกฟังก์ชันนี้เมื่อสถานะเปลี่ยน และทุก 10 วินาที (heartbeat)
-- ใช้เวลาจากเซิร์ฟเวอร์ ESP32 จึงไม่ต้องตั้งนาฬิกา
create or replace function public.device_report(p_is_on boolean, p_command_id bigint, p_ip text, p_rssi int)
returns void
language plpgsql
security definer
set search_path = public
as $$
begin
  update public.led_state set
    updated_at      = case when is_on is distinct from p_is_on
                             or last_command_id is distinct from p_command_id then now() else updated_at end,
    is_on           = p_is_on,
    last_command_id = (select id from public.led_commands where id = p_command_id),
    device_seen_at  = now(),
    device_ip       = left(p_ip, 45),
    device_rssi     = p_rssi
  where id = 1;
end $$;

revoke all on function public.device_report(boolean, bigint, text, int) from public;
grant execute on function public.device_report(boolean, bigint, text, int) to anon, authenticated;

-- หน้าเว็บไม่ต้องแก้ led_state เองแล้ว (ให้แก้ผ่าน device_report เท่านั้น)
drop policy if exists "led_state update" on public.led_state;
revoke update on public.led_state from anon, authenticated;
