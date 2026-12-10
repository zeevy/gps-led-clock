// The alarms and the reminders. Each is read when its screen opens. A change
// sends the whole list, which the clock takes in place of its own.
import { change } from './clock.js';
import { kept } from './reads.js';

export const alarms = kept('/api/alarms');
export const reminders = kept('/api/reminders');

// For each list, a promise that ends once the list is read after its last
// change, with that change: the version it was built on, the version it
// sent, and whether the clock took it.
const turns = new Map();

// Sends a whole list as `fields`, and draws `items` at once. The clock checks
// every item before it saves any, so after a refusal the list as it was is
// drawn again. That is only while the list shown is still the one this
// change drew: a list read since then is newer, and stays. The list is read
// again after either way. Resolves to the clock's words. Throws as post
// does, so a screen can show the refusal where the person is looking.
//
// `base` is the version of the list the items were built from. The clock
// refuses the change when another page changed the list since. Each change
// waits for the read after the one before. When that one was taken and was
// built on the same version, this one holds its change too, so it sends the
// version that change made. When it was refused, this one goes with its own
// base and is refused too: it must not save the old list over what the
// other page saved. Else it goes with its own base. No v from a clock that
// sends no version.
//
// When the read after the change before has drawn the clock's list over
// this one, and this one can still be taken, it is drawn again on its own
// base, so a tap made while it is sent builds on it.
async function put(list, key, items, fields, base) {
  let before = list.got.peek();
  let drawn = before.data && { ...before.data, [key]: items };
  if (drawn) list.got.value = { ...before, data: drawn };
  const last = turns.get(list);
  let done;
  turns.set(list, new Promise((r) => (done = r)));
  const prev = await last;
  const v = base == null ? null : prev?.taken && prev.base === base ? (prev.sent + 1) >>> 0 : base;
  if (drawn && prev && (prev.taken || prev.base !== base) && list.got.peek().data !== drawn) {
    before = list.got.peek();
    drawn = { ...before.data, [key]: items, version: base };
    list.got.value = { ...before, data: drawn };
  }
  let taken = false;
  try {
    const words = await change(list.path, v == null ? fields : { ...fields, v });
    taken = true;
    return words;
  } catch (e) {
    if (list.got.peek().data === drawn) list.got.value = before;
    throw e;
  } finally {
    list.read().then(() => done({ base, sent: v, taken }));
  }
}

// The list with item i changed to `item`, or taken out when `item` is
// null. i -1 adds `item` at the end.
export const withItem = (list, i, item) => (i < 0 ? [...list, item] : list.flatMap((x, j) => (j !== i ? [x] : item ? [item] : [])));

// Alarms by time of day, as the screen shows them and the page sends them.
export const byTime = (list) => [...list].sort((a, b) => a.h * 60 + a.m - (b.h * 60 + b.m));

// n, then a0 to a<n-1>, each hour,minute,days,on. `base` is the version
// of the list the items came from.
export function putAlarms(items, base) {
  const sorted = byTime(items);
  const fields = { n: sorted.length };
  sorted.forEach((a, i) => (fields[`a${i}`] = [a.h, a.m, a.days, a.on ? 1 : 0].join(',')));
  return put(alarms, 'alarms', sorted, fields, base);
}

// The fields each repeat uses. The clock wants 0 in the rest.
const USES = { once: ['year', 'month', 'day'], yearly: ['month', 'day'], monthly: ['day'], days: ['days'] };

// n, then r0 to r<n-1>, each repeat,days,year,day,month,hour,minute,countdown,text
// with every number present. The text is last, so it may hold commas.
// `base` is the version of the list the items came from.
export function putReminders(items, base) {
  const clean = items.map((r) => {
    const out = { ...r };
    for (const k of ['days', 'year', 'day', 'month']) if (!USES[r.repeat]?.includes(k)) out[k] = 0;
    return out;
  });
  const fields = { n: clean.length };
  clean.forEach((r, i) => (fields[`r${i}`] = [r.repeat, r.days, r.year, r.day, r.month, r.h, r.m, r.countdown, r.text].join(',')));
  return put(reminders, 'reminders', clean, fields, base);
}
