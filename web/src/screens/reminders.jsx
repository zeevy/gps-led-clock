// Reminders: a text the clock scrolls on a day, at a time, and when it
// falls again, with a countdown in the days before. A tap on one opens it to
// change or delete. The clock keeps as many as its answer's `max` says.
import { useState } from 'preact/hooks';
import { state } from '../data/clock.js';
import { putReminders, reminders, withItem } from '../data/lists.js';
import { hm, localDate, MONTHS, nth, whenText } from '../data/format.js';
import { Card, Chip, Icon, INPUT, Segmented, Select, Unread } from '../ui/kit.jsx';
import { BoneList } from '../ui/bones.jsx';
import { DayPick, Field, ScrollText } from '../ui/fields.jsx';
import { ItemDialog, ListCard } from '../ui/list.jsx';
import LIMITS from '../data/limits.json';

// A new reminder: once, today, at 09:00. The fields it does not use are
// filled from today when the dialog opens.
const NEW = { repeat: 'once', days: 0, year: 0, day: 0, month: 0, h: 9, m: 0, countdown: 0, text: '' };

export function Reminders() {
  const s = state.value;
  const { data, error } = reminders.use();
  // The reminder open in the dialog: its place, -1 for a new one, in the
  // list as it was when it opened, and that list's version. The list drawn
  // may change while it saves.
  const [open, setOpen] = useState(null);
  if (!data) return error ? <Card><Unread what="reminders" again={reminders.read} /></Card> : <RemindersBones />;
  const list = data.reminders;
  const v = data.version;
  const today = s.utc > 0 ? localDate(s.utc, s.off) : new Date();
  return (
    <ListCard
      title="Reminders"
      what="reminders"
      n={list.length}
      max={data.max}
      add="Add reminder"
      onAdd={() => setOpen({ i: -1, list, v })}
      empty="No reminders yet. Add one, and the clock scrolls its text on that day."
      dialog={
        open && (
          <ReminderDialog reminder={open.list[open.i] ?? NEW} isNew={open.i < 0} today={today} save={(r) => putReminders(withItem(open.list, open.i, r), open.v)} onClose={() => setOpen(null)} />
        )
      }
    >
      <ul aria-label="Reminders" class="-mx-2 grid">
        {list.map((r, i) => (
          <li class="border-b border-line py-1 first:pt-0 last:border-b-0 last:pb-0">
            <button type="button" onClick={() => setOpen({ i, list, v })} class="flex min-h-11 w-full items-center gap-3 rounded-ctl p-2 text-left hover:bg-raised">
              <span class="grid min-w-0 flex-1 gap-1">
                <span class="flex min-w-0 items-center gap-2">
                  <span class="truncate font-semibold">{r.text}</span>
                  {r.countdown > 0 && <Chip>{r.countdown} day countdown</Chip>}
                </span>
                <span class="text-sm text-muted">{whenText(r, s.h24)}</span>
              </span>
              <Icon name="chevron-right" class="text-muted" />
            </button>
          </li>
        ))}
      </ul>
    </ListCard>
  );
}

// The reminders card while the list is read: rows shaped like reminders.
export function RemindersBones({ label = 'Loading reminders' }) {
  return <BoneList title="Reminders" label={label} n={3} first="h-5 w-40" end="size-5" />;
}

// The repeats as the page names them, and as the clock does.
const REPEATS = { Once: 'once', Weekdays: 'days', Monthly: 'monthly', Yearly: 'yearly' };
// The days of each month. 29 February is fine in a yearly reminder: in
// other years it falls on 28 February.
const MONTH_DAYS = [31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31];
const DATES = Array.from({ length: 31 }, (_, i) => i + 1);
const two = (n) => String(n).padStart(2, '0');
// A date as the date box takes it: 2027-03-15.
const isoDate = (y, m, d) => `${y}-${two(m)}-${two(d)}`;

const { firstYear, lastYear, countdownMax } = LIMITS;

// What is wrong with the form, or '' when nothing is.
function check(f) {
  if (!f.text.trim()) return 'Type the text to scroll.';
  if (f.repeat === 'once' && !(f.date >= `${firstYear}-01-01` && f.date <= `${lastYear}-12-31`)) return `Pick a date from ${firstYear} to ${lastYear}.`;
  if (f.repeat === 'days' && !f.days) return 'Pick at least one day.';
  if (f.repeat === 'yearly' && f.day > MONTH_DAYS[f.month - 1]) return `${MONTHS[f.month - 1]} has ${MONTH_DAYS[f.month - 1]} days.`;
  if (!f.time) return 'Set the time.';
  if (f.countdown === '' || +f.countdown > countdownMax) return `The countdown is 0 to ${countdownMax} days.`;
  return '';
}

// One reminder: its text, how it repeats and only the fields that repeat
// uses, its time and its countdown.
function ReminderDialog({ reminder: r, isNew, today, save, onClose }) {
  const [f, setF] = useState(() => {
    const [y, mo, d] = [today.getUTCFullYear(), today.getUTCMonth() + 1, today.getUTCDate()];
    return {
      text: r.text,
      repeat: r.repeat,
      date: r.year ? isoDate(r.year, r.month, r.day) : isoDate(y, mo, d),
      day: r.day || d,
      month: r.month || mo,
      days: r.days || 62,
      time: hm(r.h, r.m, true),
      countdown: String(r.countdown),
    };
  });
  const set = (k) => (v) => setF((o) => ({ ...o, [k]: v }));
  const item = () => {
    const [h, m] = f.time.split(':').map(Number);
    const [year, month, day] = f.repeat === 'once' ? f.date.split('-').map(Number) : [0, f.month, f.day];
    return { repeat: f.repeat, days: f.days, year, day, month, h, m, countdown: +f.countdown, text: f.text };
  };
  const repeat = Object.keys(REPEATS).find((k) => REPEATS[k] === f.repeat) ?? 'Once';
  return (
    <ItemDialog title={isNew ? 'New reminder' : 'Edit reminder'} isNew={isNew} check={() => check(f)} item={item} save={save} onClose={onClose}>
      <Field label="Text" group>
        <ScrollText label="Text" value={f.text} onChange={set('text')} placeholder="Such as CHRISTMAS" />
      </Field>
      <Field label="Repeats" group>
        <Segmented label="Repeats" options={Object.keys(REPEATS)} value={repeat} onChange={(o) => set('repeat')(REPEATS[o])} />
      </Field>
      {f.repeat === 'once' && (
        <Field label="Date">
          <input type="date" aria-label="Date" class={`${INPUT} num`} value={f.date} onInput={(e) => set('date')(e.currentTarget.value)} />
        </Field>
      )}
      {f.repeat === 'days' && (
        <Field label="Days" group>
          <DayPick value={f.days} onChange={set('days')} />
        </Field>
      )}
      {f.repeat === 'monthly' && (
        <Field label="Day of the month">
          <Select label="Day of the month" value={String(f.day)} onChange={(v) => set('day')(+v)}>
            {DATES.map((d) => (
              <option value={String(d)}>{nth(d)}</option>
            ))}
          </Select>
        </Field>
      )}
      {f.repeat === 'monthly' && f.day > 28 && <p class="-mt-2 text-xs text-muted">In a shorter month it falls on the last day.</p>}
      {f.repeat === 'yearly' && (
        <div class="grid grid-cols-2 gap-2">
          <Field label="Day">
            <Select label="Day" value={String(f.day)} onChange={(v) => set('day')(+v)}>
              {DATES.map((d) => (
                <option value={String(d)}>{d}</option>
              ))}
            </Select>
          </Field>
          <Field label="Month">
            <Select label="Month" value={String(f.month)} onChange={(v) => set('month')(+v)}>
              {MONTHS.map((name, i) => (
                <option value={String(i + 1)}>{name}</option>
              ))}
            </Select>
          </Field>
        </div>
      )}
      <div class="grid grid-cols-2 gap-2">
        <Field label="Time">
          <input type="time" aria-label="Time" class={`${INPUT} num`} value={f.time} onInput={(e) => set('time')(e.currentTarget.value)} />
        </Field>
        <Field label="Countdown days">
          <input
            aria-label="Countdown days"
            class={`${INPUT} num`}
            inputmode="numeric"
            autocomplete="off"
            maxLength={String(countdownMax).length}
            value={f.countdown}
            onInput={(e) => {
              const digits = e.currentTarget.value.replace(/\D/g, '');
              e.currentTarget.value = digits;
              set('countdown')(digits);
            }}
          />
        </Field>
      </div>
      <p class="-mt-2 text-xs text-muted">The countdown scrolls as 12 DAYS TO {f.text.trim() || 'CHRISTMAS'} in the days before. 0 for none.</p>
    </ItemDialog>
  );
}
