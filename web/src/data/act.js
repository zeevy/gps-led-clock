// A change on the clock from a screen, and the short notes the page shows
// over the screen. The changes that touch no list and no setting are here
// too: the time, a restart, signing out and the message.
import { signal } from '@preact/signals';
import { change, signedIn } from './clock.js';

// Short notes over the screen, each gone after four seconds.
export const notes = signal([]);
export function say(text, tone = 'good') {
  const note = { text, tone };
  notes.value = [...notes.value, note];
  setTimeout(() => (notes.value = notes.value.filter((n) => n !== note)), 4000);
}

// A refusal, said in the clock's own words. One for the PIN opens the PIN
// dialog instead, so it is not said.
export function refused(e) {
  if (e.status !== 403) say(e.message, 'bad');
}

// Sends a change. Resolves true when the clock took it. `tell` also shows
// the clock's answer, such as "Time set.", for an action whose result the
// screen does not show by itself.
export function act(path, fields, tell = false) {
  return change(path, fields).then(
    (words) => {
      if (tell && words) say(words);
      return true;
    },
    (e) => {
      refused(e);
      return false;
    },
  );
}

// Sets the clock's time from this browser's.
export const setTime = () => act('/api/time', { t: Date.now() }, true);

// Restarts the clock. Resolves true when it took the order.
export const restart = () => act('/api/reboot', {}, true);

// The clock ends this browser's session. The PIN is asked for again only at
// the next change.
export async function signOut() {
  if (await act('/api/logout', {}, true)) signedIn.value = false;
}

// A text the clock scrolls now: once when `minutes` is 0, else again and
// again for that many minutes. Resolves true when the clock took it.
export const sendMessage = (text, minutes) => act('/api/message', { text, minutes }, true);

// Stops the message the clock shows.
export const stopMessage = () => act('/api/message/stop', {});
