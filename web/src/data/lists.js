// The alarms and the reminders. Each is read when its screen opens. A change
// sends the whole list, which the clock takes in place of its own.
import { change } from './clock.js';
import { kept } from './reads.js';

export const alarms = kept('/api/alarms');
export const reminders = kept('/api/reminders');

// Sends a whole list as `fields`, and draws `items` at once. The clock checks
// every item before it saves any, so after a refusal the list as it was is
// drawn again. The list is read again after either way. Resolves to the
// clock's words. Throws as post does, so a screen can show the refusal
// where the person is looking.
async function put(list, key, items, fields) {
  const before = list.got.peek();
  if (before.data) list.got.value = { ...before, data: { ...before.data, [key]: items } };
  try {
    return await change(list.path, fields);
  } catch (e) {
    list.got.value = before;
    throw e;
  } finally {
    list.read();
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
