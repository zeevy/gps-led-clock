// The alarms and the reminders. Each is read when its screen opens. A change
// sends the whole list, which the clock takes in place of its own.
import { change } from './clock.js';
import { kept } from './reads.js';

// A read draws the changes on their way over the list again, also one made
// when the screen opens while a change is sent.
export const alarms = kept('/api/alarms', (data) => redraw(alarms, data));
export const reminders = kept('/api/reminders', (data) => redraw(reminders, data));

// For each list: a promise that ends once the list is read after its last
// change, with that change: the version it was built on, the version it
// sent, and whether the clock took it. The changes on their way, oldest
// first. The versions the clock refused as old. And the list as the clock
// last had it: the one read last, or the one it took since.
const turns = new Map();
const onWay = new Map();
const old = new Map();
const known = new Map();

// Draws the clock's list with the newest change on its way over it, while
// the clock can still take that change. Every tap builds on the change before
// it, so the newest holds them all. A drawn list keeps the version its items
// were built on, so a tap on it is refused when they are old. `read` is a
// list just read from the clock.
function redraw(list, read) {
  if (read) known.set(list, read);
  const clock = known.get(list);
  if (!clock) return;
  let change = null;
  for (const c of onWay.get(list) ?? []) if (!old.get(list).has(c.base)) change = c;
  let data = clock;
  if (change) {
    data = { ...clock, [change.key]: change.items, version: change.base };
  }
  if (data !== list.got.peek().data) list.got.value = { ...list.got.peek(), data };
}

// Sends a whole list as `fields`, and draws `items` at once, unless the
// version they were built on was refused already. The clock checks
// every item before it saves any, so after a refusal the list is drawn as the
// clock had it. The list is read again after either way. Resolves to the
// clock's words. Throws as post does, so a screen can show the refusal where
// the person is looking.
//
// `base` is the version of the list the items were built from. The clock
// refuses the change (409) when another page changed the list since, and then
// every change built on that version is refused too: it must not save the old
// list over what the other page saved. Each change waits for the read after
// the one before. When that one was taken and was built on the same version,
// this one holds its change too, so it sends the version that change made.
// Else it goes with its own base. A change the clock did not answer does not
// mark its version as old, so the next one stays drawn. No v from a clock
// that sends no version.
async function put(list, key, items, fields, base) {
  if (!onWay.has(list)) {
    onWay.set(list, []);
    old.set(list, new Set());
  }
  const mine = { key, items, base };
  onWay.get(list).push(mine);
  redraw(list);
  const last = turns.get(list);
  let done;
  turns.set(list, new Promise((r) => (done = r)));
  const prev = await last;
  const v = base == null ? null : prev?.taken && prev.base === base ? (prev.sent + 1) >>> 0 : base;
  let taken = false;
  try {
    const words = await change(list.path, v == null ? fields : { ...fields, v });
    taken = true;
    const clock = known.get(list);
    if (clock) known.set(list, { ...clock, [key]: items, version: v == null ? clock.version : (v + 1) >>> 0 });
    return words;
  } catch (e) {
    if (e.status === 409) old.get(list).add(base);
    throw e;
  } finally {
    onWay.get(list).splice(onWay.get(list).indexOf(mine), 1);
    redraw(list);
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
