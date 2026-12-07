// Alarms: the list by time of day, each with its days and a switch that
// saves at once. A tap on an alarm opens it to change or delete. The clock
// keeps as many as its answer's `max` says.
import { useState } from 'preact/hooks';
import { state } from '../data/clock.js';
import { refused } from '../data/act.js';
import { alarms, byTime, putAlarms, withItem } from '../data/lists.js';
import { daysText, hm } from '../data/format.js';
import { Button, Card, INPUT, Loading, Modal, Switch, Unread } from '../ui/kit.jsx';
import { DayPick } from '../ui/fields.jsx';

// A new alarm starts at 07:00, Monday to Friday.
const NEW = { h: 7, m: 0, days: 62, on: true };

export function Alarms() {
  const h24 = state.value.h24;
  const { data, error } = alarms.use();
  // The alarm open in the dialog: its place, -1 for a new one, in the list
  // as it was when it opened. The list drawn may change while it saves.
  const [open, setOpen] = useState(null);
  if (!data) return <Card>{error ? <Unread what="alarms" again={alarms.read} /> : <Loading />}</Card>;
  const list = byTime(data.alarms);
  const full = list.length >= data.max;
  return (
    <Card
      title="Alarms"
      end={
        <Button small icon="plus" disabled={full} onClick={() => setOpen({ i: -1, list })}>
          Add alarm
        </Button>
      }
    >
      {list.length === 0 ? (
        <p class="text-muted">No alarms yet. Add one, and the clock rings at that time on the days you pick.</p>
      ) : (
        <ul aria-label="Alarms" class="grid">
          {list.map((a, i) => {
            const at = hm(a.h, a.m, h24);
            const days = daysText(a.days);
            return (
              <li class="flex items-center gap-3 border-b border-line py-3 first:pt-0 last:border-b-0 last:pb-0">
                <button type="button" aria-label={`Edit alarm ${at}, ${days}`} onClick={() => setOpen({ i, list })} class="grid min-w-0 flex-1 text-left">
                  <span class={`num text-2xl ${a.on ? '' : 'text-muted'}`}>{at}</span>
                  <span class="truncate text-sm text-muted">{days}</span>
                </button>
                <div class="w-28 shrink-0">
                  <Switch label={`Alarm ${at}`} text={a.on ? 'On' : 'Off'} on={a.on} onChange={(on) => putAlarms(withItem(list, i, { ...a, on })).catch(refused)} />
                </div>
              </li>
            );
          })}
        </ul>
      )}
      <p class={`mt-4 text-sm ${full ? 'text-warn' : 'text-muted'}`}>{full ? `The clock keeps ${data.max} alarms at most. Delete one to add another.` : `${list.length} of ${data.max} alarms.`}</p>
      {open && <AlarmDialog alarm={open.list[open.i] ?? NEW} isNew={open.i < 0} save={(a) => putAlarms(withItem(open.list, open.i, a))} onClose={() => setOpen(null)} />}
    </Card>
  );
}

// One alarm: its time and its days. Delete is there only for one already in
// the list. The clock's refusal shows here, as the dialog covers the notes.
function AlarmDialog({ alarm, isNew, save, onClose }) {
  const [time, setTime] = useState(hm(alarm.h, alarm.m, true));
  const [days, setDays] = useState(alarm.days);
  const [busy, setBusy] = useState('');
  const [error, setError] = useState('');
  // Sends the list with this alarm as `a`, or without it for null.
  async function send(which, a) {
    setBusy(which);
    setError('');
    try {
      await save(a);
      onClose();
    } catch (x) {
      setError(x.message);
      setBusy('');
    }
  }
  function submit(e) {
    e.preventDefault();
    if (!time) return setError('Set the time.');
    if (!days) return setError('Pick at least one day.');
    const [h, m] = time.split(':').map(Number);
    // Saved from here, it is on: it was set to ring.
    send('save', { h, m, days, on: true });
  }
  return (
    <Modal
      title={isNew ? 'New alarm' : 'Edit alarm'}
      onClose={onClose}
      onSubmit={submit}
      actions={
        <>
          {!isNew && (
            <Button kind="danger" icon="trash-2" class="order-first mr-auto" busy={busy === 'delete'} disabled={!!busy} onClick={() => send('delete', null)}>
              Delete
            </Button>
          )}
          <Button type="submit" busy={busy === 'save'} disabled={!!busy}>
            Save
          </Button>
        </>
      }
    >
      <label class="grid gap-1">
        <span class="label">Time</span>
        <input type="time" aria-label="Time" class={`${INPUT} num`} value={time} onInput={(e) => setTime(e.currentTarget.value)} />
      </label>
      <div class="grid gap-1">
        <span class="label">Days</span>
        <DayPick value={days} onChange={setDays} />
      </div>
      {error && <p class="text-sm text-bad">{error}</p>}
    </Modal>
  );
}
