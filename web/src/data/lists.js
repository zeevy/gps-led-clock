// The alarms and the reminders. Each is read when its screen opens. A change
// sends the whole list, which the clock takes in place of its own.
import { change } from './clock.js';
import { kept } from './reads.js';

export const alarms = kept('/api/alarms');
export const reminders = kept('/api/reminders');

// For each list, a promise that ends once the list is read after its last
// change, with whether the clock took that change.
const turns = new Map();

// Sends a whole list as `fields`, and draws `items` at once. The clock checks
// every item before it saves any, so after a refusal the list as it was is
// drawn again. The list is read again after either way. Resolves to the
// clock's words. Throws as post does, so a screen can show the refusal
// where the person is looking.
//
// v is the version of the list as read. The clock refuses the change when
// another page changed the list since. Each change waits for the read after
// the one before, so it sends the version this page's own change made. When
// the change before was refused, this one was built on the same old list, so
// it goes with the old version and is refused too: it must not save the old
// list over what the other page saved. No v before the list is read, or from
// a clock that sends no version.
async function put(list, key, items, fields) {
  const before = list.got.peek();
  if (before.data) list.got.value = { ...before, data: { ...before.data, [key]: items } };
  const last = turns.get(list);
  let done;
  turns.set(list, new Promise((r) => (done = r)));
  const lastTaken = await last;
  let taken = false;
  try {
    const v = lastTaken === false ? before.data?.version : list.got.peek().data?.version;
    const words = await change(list.path, v == null ? fields : { ...fields, v });
    taken = true;
    return words;
  } catch (e) {
    list.got.value = before;
    throw e;
  } finally {
    list.read().then(() => done(taken));
  }
}

// The list with item i changed to `item`, or taken out when `item` is
// null. i -1 adds `item` at the end.
export const withItem = (list, i, item) => (i < 0 ? [...list, item] : list.flatMap((x, j) => (j !== i ? [x] : item ? [item] : [])));

// Alarms by time of day, as the screen shows them and the page sends them.
export const byTime = (list) => [...list].sort((a, b) => a.h * 60 + a.m - (b.h * 60 + b.m));

// n, then a0 to a<n-1>, each hour,minute,days,on.
export function putAlarms(items) {
  const sorted = byTime(items);
  const fields = { n: sorted.length };
  sorted.forEach((a, i) => (fields[`a${i}`] = [a.h, a.m, a.days, a.on ? 1 : 0].join(',')));
  return put(alarms, 'alarms', sorted, fields);
}

// The fields each repeat uses. The clock wants 0 in the rest.
const USES = { once: ['year', 'month', 'day'], yearly: ['month', 'day'], monthly: ['day'], days: ['days'] };

// n, then r0 to r<n-1>, each repeat,days,year,day,month,hour,minute,countdown,text
// with every number present. The text is last, so it may hold commas.
export function putReminders(items) {
  const clean = items.map((r) => {
    const out = { ...r };
    for (const k of ['days', 'year', 'day', 'month']) if (!USES[r.repeat]?.includes(k)) out[k] = 0;
    return out;
  });
  const fields = { n: clean.length };
  clean.forEach((r, i) => (fields[`r${i}`] = [r.repeat, r.days, r.year, r.day, r.month, r.h, r.m, r.countdown, r.text].join(',')));
  return put(reminders, 'reminders', clean, fields);
}
