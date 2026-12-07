// A change on the clock from a screen, and the short notes the page shows
// over the screen.
import { signal } from '@preact/signals';
import { change } from './clock.js';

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
