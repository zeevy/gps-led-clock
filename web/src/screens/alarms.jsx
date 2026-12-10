// Alarms: the list by time of day, each with its days and a switch that
// saves at once. A tap on an alarm opens it to change or delete. The clock
// keeps as many as its answer's `max` says.
import { useState } from 'preact/hooks';
import { state } from '../data/clock.js';
import { refused } from '../data/act.js';
import { alarms, byTime, putAlarms, withItem } from '../data/lists.js';
import { daysText, hm } from '../data/format.js';
import { Card, INPUT, Switch, Unread } from '../ui/kit.jsx';
import { BoneList } from '../ui/bones.jsx';
import { DayPick, Field } from '../ui/fields.jsx';
import { ItemDialog, ListCard } from '../ui/list.jsx';

// A new alarm starts at 07:00, Monday to Friday.
const NEW = { h: 7, m: 0, days: 62, on: true };

export function Alarms() {
  const h24 = state.value.h24;
  const { data, error } = alarms.use();
  // The alarm open in the dialog: its place, -1 for a new one, in the list
  // as it was when it opened, and that list's version. The list drawn may
  // change while it saves.
  const [open, setOpen] = useState(null);
  if (!data) return error ? <Card><Unread what="alarms" again={alarms.read} /></Card> : <AlarmsBones />;
  const list = byTime(data.alarms);
  const v = data.version;
  return (
    <ListCard
      title="Alarms"
      what="alarms"
      n={list.length}
      max={data.max}
      add="Add alarm"
      onAdd={() => setOpen({ i: -1, list, v })}
      empty="No alarms yet. Add one, and the clock rings at that time on the days you pick."
      dialog={open && <AlarmDialog alarm={open.list[open.i] ?? NEW} isNew={open.i < 0} save={(a) => putAlarms(withItem(open.list, open.i, a), open.v)} onClose={() => setOpen(null)} />}
    >
      <ul aria-label="Alarms" class="grid">
        {list.map((a, i) => {
          const at = hm(a.h, a.m, h24);
          const days = daysText(a.days);
          return (
            <li class="flex items-center gap-3 border-b border-line py-3 first:pt-0 last:border-b-0 last:pb-0">
              <button type="button" aria-label={`Edit alarm ${at}, ${days}`} onClick={() => setOpen({ i, list, v })} class="grid min-w-0 flex-1 text-left">
                <span class={`num text-2xl ${a.on ? '' : 'text-muted'}`}>{at}</span>
                <span class="truncate text-sm text-muted">{days}</span>
              </button>
              <div class="w-28 shrink-0">
                <Switch label={`Alarm ${at}`} text={a.on ? 'On' : 'Off'} on={a.on} onChange={(on) => putAlarms(withItem(list, i, { ...a, on }), v).catch(refused)} />
              </div>
            </li>
          );
        })}
      </ul>
    </ListCard>
  );
}

// The alarms card while the list is read: rows shaped like alarms, each
// with its switch.
export function AlarmsBones({ label = 'Loading alarms' }) {
  return <BoneList title="Alarms" label={label} n={3} first="h-7 w-24" end="h-11 w-28" />;
}

// One alarm: its time and its days. Saved from here, it is on: it was set
// to ring.
function AlarmDialog({ alarm, isNew, save, onClose }) {
  const [time, setTime] = useState(hm(alarm.h, alarm.m, true));
  const [days, setDays] = useState(alarm.days);
  const check = () => (!time ? 'Set the time.' : !days ? 'Pick at least one day.' : '');
  const item = () => {
    const [h, m] = time.split(':').map(Number);
    return { h, m, days, on: true };
  };
  return (
    <ItemDialog title={isNew ? 'New alarm' : 'Edit alarm'} isNew={isNew} check={check} item={item} save={save} onClose={onClose}>
      <Field label="Time">
        <input type="time" aria-label="Time" class={`${INPUT} num`} value={time} onInput={(e) => setTime(e.currentTarget.value)} />
      </Field>
      <Field label="Days" group>
        <DayPick value={days} onChange={setDays} />
      </Field>
    </ItemDialog>
  );
}
