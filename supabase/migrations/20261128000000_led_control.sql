-- ตารางสำหรับระบบควบคุม LED Arduino Uno (GitHub Pages + Supabase)

-- 1) บันทึกคำสั่งเปิด/ปิดทุกครั้ง
create table if not exists public.led_commands (
  id          bigint generated always as identity primary key,
  created_at  timestamptz not null default now(),
  state       boolean not null,                       -- true = เปิด, false = ปิด
  source      text not null default 'web' check (char_length(source) <= 40),
  client_id   text check (char_length(client_id) <= 64)
);
create index if not exists led_commands_created_at_idx on public.led_commands (created_at desc);

-- 2) สถานะจริงของ LED (แถวเดียว id = 1) อัปเดตเมื่อบอร์ดตอบกลับ
create table if not exists public.led_state (
  id               smallint primary key default 1 check (id = 1),
  is_on            boolean not null default false,
  updated_at       timestamptz not null default now(),
  last_command_id  bigint references public.led_commands(id) on delete set null
);
insert into public.led_state (id) values (1) on conflict (id) do nothing;

-- 3) Row Level Security (เดโม: ใครเปิดหน้าเว็บก็สั่งได้)
alter table public.led_commands enable row level security;
alter table public.led_state    enable row level security;

drop policy if exists "led_commands read"   on public.led_commands;
drop policy if exists "led_commands insert" on public.led_commands;
drop policy if exists "led_state read"      on public.led_state;
drop policy if exists "led_state update"    on public.led_state;

create policy "led_commands read"   on public.led_commands for select to anon, authenticated using (true);
create policy "led_commands insert" on public.led_commands for insert to anon, authenticated with check (true);
create policy "led_state read"      on public.led_state    for select to anon, authenticated using (true);
create policy "led_state update"    on public.led_state    for update to anon, authenticated using (id = 1) with check (id = 1);

grant select, insert on public.led_commands to anon, authenticated;
grant select, update on public.led_state    to anon, authenticated;

-- 4) เปิด Realtime ให้ทั้งสองตาราง
do $$
begin
  if not exists (select 1 from pg_publication_tables where pubname = 'supabase_realtime' and tablename = 'led_commands') then
    alter publication supabase_realtime add table public.led_commands;
  end if;
  if not exists (select 1 from pg_publication_tables where pubname = 'supabase_realtime' and tablename = 'led_state') then
    alter publication supabase_realtime add table public.led_state;
  end if;
end $$;
