// What the page reads from the clock besides its state: the settings, the
// Wi-Fi, Home Assistant and the hardware facts here, the alarms and the
// reminders in lists.js. Each is read when a screen that shows it opens, and kept, so a
// screen opened again shows it straight away. The changes to them are here
// too. Each resolves true when the clock took it.
import { signal } from '@preact/signals';
import { useEffect } from 'preact/hooks';
import { getJson } from './clock.js';
import { act } from './act.js';

// How many reads are on their way, for the loading streak under the header.
export const reading = signal(0);

// One thing read from the clock. use() gives a screen { data, error } and
// reads it again each time the screen opens. data is the last good read.
// `after(data)` runs after each good read.
export function kept(path, after) {
  const got = signal({ data: null, error: null });
  let last = 0; // the newest read: the answer to an older one is dropped
  async function read() {
    const mine = ++last;
    reading.value++;
    try {
      const data = await getJson(path);
      if (mine === last) {
        got.value = { data, error: null };
        after?.(data);
      }
    } catch (error) {
      if (mine === last) got.value = { data: got.peek().data, error };
    } finally {
      reading.value--;
    }
  }
  return {
    path,
    read,
    got,
    use() {
      useEffect(() => {
        read();
      }, []);
      return got.value;
    },
  };
}

const settings = kept('/api/settings');
export const wifi = kept('/api/wifi');
// Home Assistant: on or off, the broker and its login, and what the link is
// doing. The saved password never comes, only whether there is one.
export const ha = kept('/api/ha');
// The chip, its memory and sensors, and the GPS counts.
export const system = kept('/api/system');
// The pins in use, the board's own and the ones each job may move to.
export const pins = kept('/api/pins');

// Starts a scan for networks. The Wi-Fi details say when it is done.
export const scanWifi = () => act('/api/wifi/scan', {});

// Joins a network. The password goes only when one is typed: with the saved
// name the clock then keeps the saved password, and with a new name it joins
// an open network.
export const joinWifi = (ssid, pass) => act(wifi.path, pass ? { ssid, pass } : { ssid }, true);

// Changes Home Assistant: only the fields given, such as on, the broker or
// the login.
export const saveHa = (fields) => act(ha.path, fields, true);

// Moves the pins, each job to its pin. The clock restarts with them.
export const savePins = (fields) => act(pins.path, fields, true);

// The changes sent and not yet answered, drawn over the settings read, so a
// control shows its new value at once.
const drawn = signal([]);

// The settings, with the changes on their way drawn over them.
export function useSettings() {
  const { data, error } = settings.use();
  const shown = data && Object.assign({}, data, ...drawn.value.map((d) => d.fields));
  return { settings: shown, error, again: settings.read };
}

// Saves settings. `send` is the form fields, `draw` the same values as the
// JSON has them, drawn at once. The clock checks every field before it saves
// any, so a refusal changed nothing, and the drawing goes. Resolves true
// when the clock took it.
export async function save(send, draw = send) {
  const mark = { fields: draw };
  drawn.value = [...drawn.value, mark];
  const took = await act('/api/settings', send);
  const now = settings.got.peek();
  if (took && now.data) settings.got.value = { ...now, data: { ...now.data, ...draw } };
  drawn.value = drawn.value.filter((d) => d !== mark);
  return took;
}
