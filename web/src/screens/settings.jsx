// Settings, in groups: the time, the brightness, the sound, the scroll, the
// place for the sun times, power and Home Assistant. One group shows at a
// time, its tiles beside it on a laptop and under it on a phone. A switch, a
// choice or a slider goes to the clock at once and is drawn at once. A
// refusal puts back what the clock has. Typed text has its own Save button.
import { useEffect, useRef, useState } from 'preact/hooks';
import { ha, save, useSettings } from '../data/reads.js';
import { act, say } from '../data/act.js';
import { hour, WELCOME_MAX, welcomeText } from '../data/format.js';
import LIMITS from '../data/limits.json';
import { withMotion } from '../data/motion.js';
import { phoneZone, ZONE_NAMES, ZONES } from '../data/zone.js';
import { Ask, Banner, Button, Card, Chip, Icon, INPUT, Loading, Modal, Segmented, Select, SettingRow, Slider, StatusHead, Switch, Unread, useQuiet } from '../ui/kit.jsx';

// Each group: its name and icon on its tile, the names of its settings for
// the line under its name, and its rows. `typed`: it has text that goes to
// the clock with its own Save button.
const GROUPS = [
  { name: 'Time', icon: 'clock', rows: ['Time zone', 'Clock face'], view: TimeRows },
  { name: 'Brightness', icon: 'sun', rows: ['Dim by', 'Day brightness', 'Night brightness', 'Night hours'], view: BrightnessRows },
  { name: 'Sound', icon: 'volume-2', rows: ['Hourly chime'], view: SoundRows },
  { name: 'Scroll', icon: 'scroll-text', rows: ['Info scroll', 'Welcome text'], view: ScrollRows, typed: true },
  { name: 'Place', icon: 'map-pin', rows: ['Place for sun times'], view: PlaceRows, typed: true },
  { name: 'Power', icon: 'power', rows: ['Power saving'], view: PowerRows },
  { name: 'Home Assistant', icon: 'house', rows: ['Home Assistant', 'Broker', 'Login'], view: HaRows, typed: true },
];

const many = (n) => `${n} ${n === 1 ? 'setting' : 'settings'}`;

export function Settings() {
  const { settings: st, error, again } = useSettings();
  const [name, setName] = useState(GROUPS[0].name);
  if (!st) return <Card>{error ? <Unread what="settings" again={again} /> : <Loading />}</Card>;
  const here = GROUPS.find((g) => g.name === name);
  return (
    <div class="grid grid-cols-1 gap-4">
      <Card>
        <div class="grid grid-cols-1 gap-4 md:grid-cols-[minmax(0,1fr)_26rem] md:items-center">
          <div class="grid min-w-0 grid-cols-1 gap-3">
            <StatusHead icon={here.icon} title={here.name} sub={`${many(here.rows.length)} · ${here.rows.join(', ')}`} />
            <p class="flex flex-wrap items-center gap-2 text-sm text-muted">
              <Chip tone="good">Saved</Chip>
              {here.typed ? 'Typed text goes with its Save button' : 'A change goes to the clock at once'}
            </p>
          </div>
          <nav class="grid grid-cols-4 gap-1 sm:gap-2" aria-label="Groups">
            {GROUPS.map((g) => (
              <button
                type="button"
                aria-current={g === here ? 'page' : undefined}
                onClick={() => withMotion(() => setName(g.name))}
                class={`grid min-h-16 place-items-center content-center gap-1 rounded-ctl px-1 py-2 text-center text-xs leading-4 ${g === here ? 'bg-accent-soft font-semibold text-accent-ink' : 'bg-raised hover:text-ink'}`}
              >
                <Icon name={g.icon} />
                <span>{g.name}</span>
              </button>
            ))}
          </nav>
        </div>
      </Card>
      <Card>
        <h2 class="sr-only">{here.name}</h2>
        <div class="grid">
          <here.view st={st} again={again} />
        </div>
      </Card>
    </div>
  );
}

// A zone with its rule, as the clock takes them: both together.
const saveZone = (zone) => save({ zone, rule: ZONES[zone] });

// A zone name to read: America/New_York as America / New York.
const zoneWords = (z) => z.replace(/_/g, ' ').replace(/\//g, ' / ');

function TimeRows({ st }) {
  const [picking, setPicking] = useState(false);
  // A clock whose zone came from its build settings has none named. The
  // phone's zone stands in, if the list has it, until it is saved.
  const phone = phoneZone();
  const fromBuild = st.zone === '';
  const shown = fromBuild ? phone : st.zone;
  const H24 = ['12 hour', '24 hour'];
  return (
    <>
      {fromBuild && (
        <div class="mb-4">
          <Banner
            icon="info"
            action={
              shown && (
                <Button small onClick={() => saveZone(shown)}>
                  Save {shown}
                </Button>
              )
            }
          >
            {shown ? `The time zone was set when the clock was built. This phone is in ${shown}. Save it to the clock?` : 'The time zone was set when the clock was built. Pick it from the list to save it.'}
          </Banner>
        </div>
      )}
      <SettingRow icon="globe" title="Time zone" note={fromBuild ? 'Not saved yet' : 'Summer time is included'}>
        <button type="button" aria-label="Time zone" onClick={() => setPicking(true)} class={`${INPUT} flex items-center justify-between gap-2 text-left`}>
          <span class="truncate">{shown ? zoneWords(shown) : 'Pick a zone'}</span>
          <Icon name="search" class="text-muted" />
        </button>
      </SettingRow>
      <SettingRow icon="clock-4" title="Clock face">
        <Segmented label="Clock face" options={H24} value={H24[+st.h24]} onChange={(o) => save({ h24: H24.indexOf(o) }, { h24: o === H24[1] })} />
      </SettingRow>
      {picking && <ZonePicker now={shown} onClose={() => setPicking(false)} />}
    </>
  );
}

// The zone list with a search. A tap on a zone saves it.
function ZonePicker({ now, onClose }) {
  const [q, setQ] = useState('');
  const box = useRef();
  useEffect(() => box.current?.focus(), []);
  const key = q.trim().toLowerCase().replace(/\s+/g, '_');
  const found = key ? ZONE_NAMES.filter((z) => z.toLowerCase().includes(key)) : ZONE_NAMES;
  const pick = (z) => {
    onClose();
    saveZone(z);
  };
  return (
    <Modal title="Time zone" onClose={onClose}>
      <label class="relative block">
        <Icon name="search" class="pointer-events-none absolute top-1/2 left-4 -translate-y-1/2 text-muted" />
        <input ref={box} type="search" aria-label="Search zones" placeholder="City or region, such as Kolkata" class={`${INPUT} pl-11`} value={q} onInput={(e) => setQ(e.currentTarget.value)} autocomplete="off" />
      </label>
      <div class="-mx-2 grid max-h-[50vh] content-start overflow-y-auto" role="listbox" aria-label="Zones">
        {found.length === 0 && <p class="px-2 text-sm text-muted">No zone has that name.</p>}
        {found.map((z) => (
          <button type="button" role="option" aria-selected={z === now} onClick={() => pick(z)} class={`flex min-h-11 items-center justify-between gap-2 rounded-ctl px-2 text-left ${z === now ? 'bg-accent-soft font-semibold text-accent-ink' : 'hover:bg-raised'}`}>
            <span class="truncate">{zoneWords(z)}</span>
            {z === now && <Icon name="check" size={18} />}
          </button>
        ))}
      </div>
    </Modal>
  );
}

const MODES = { Sun: 'sun', Hours: 'hours', 'Light sensor': 'ldr' };
const MODE_NOTE = {
  sun: 'Dims from sunset to sunrise. Needs the place under Place.',
  hours: 'Dims in the night hours.',
  ldr: 'Follows the light sensor.',
};
const HOURS = Array.from({ length: 24 }, (_, h) => h);

function BrightnessRows({ st }) {
  const mode = Object.keys(MODES).find((k) => MODES[k] === st.briMode) ?? 'Sun';
  const noPlace = st.briMode === 'sun' && st.lat == null;
  return (
    <>
      <SettingRow icon="sun-moon" title="Dim by" note={noPlace ? 'Set the place under Place. Without it the clock cannot tell sunset.' : MODE_NOTE[st.briMode]} warn={noPlace}>
        <Segmented label="Dim by" options={Object.keys(MODES)} value={mode} onChange={(o) => save({ briMode: MODES[o] })} />
      </SettingRow>
      <SettingRow icon="sun" title="Day brightness" note={`0 is the lowest, ${LIMITS.brightnessMax} the highest`}>
        <Level label="Day brightness" value={st.dayBri} field="dayBri" />
      </SettingRow>
      <SettingRow icon="moon" title="Night brightness" note={`0 is the lowest, ${LIMITS.brightnessMax} the highest`}>
        <Level label="Night brightness" value={st.nightBri} field="nightBri" />
      </SettingRow>
      <SettingRow icon="moon-star" title="Night hours" note="For Hours, and the quiet hours of the chime">
        <div class="grid grid-cols-2 gap-2">
          <HourPick label="Night from" short="From" value={st.nightFrom} field="nightFrom" h24={st.h24} />
          <HourPick label="Night to" short="To" value={st.nightTo} field="nightTo" h24={st.h24} />
        </div>
      </SettingRow>
    </>
  );
}

// A brightness, 0 to the clock's highest, as a slider. It is sent once the finger stops.
function Level({ label, value, field }) {
  const [held, setHeld] = useState(null);
  const quiet = useQuiet(async (v) => {
    if (v !== value) await save({ [field]: v });
    setHeld(null);
  });
  const now = held ?? value;
  return (
    <div class="flex items-center gap-4">
      <Slider
        label={label}
        min={0}
        max={LIMITS.brightnessMax}
        value={now}
        onInput={(v) => {
          setHeld(v);
          quiet.later(v);
        }}
      />
      <span class="num w-6 text-right" aria-hidden="true">
        {now}
      </span>
    </div>
  );
}

function HourPick({ label, short, value, field, h24 }) {
  return (
    <label class="grid gap-1">
      <span class="label">{short}</span>
      <Select label={label} value={String(value)} onChange={(v) => save({ [field]: +v })}>
        {HOURS.map((h) => (
          <option value={String(h)}>{hour(h, h24)}</option>
        ))}
      </Select>
    </label>
  );
}

// The info scroll's choices, in seconds.
const EVERY = [
  [60, '1 min'],
  [150, '2 min 30 s'],
  [300, '5 min'],
  [600, '10 min'],
  [900, '15 min'],
  [1800, '30 min'],
  [3600, '60 min'],
];

function SoundRows({ st }) {
  const quiet = `${hour(st.nightFrom, st.h24)} to ${hour(st.nightTo, st.h24)}`;
  return (
    <SettingRow icon="bell-ring" title="Hourly chime" note={`A short beep on the hour. Quiet in the night hours, ${quiet}.`}>
      <Switch label="Hourly chime" text={st.chime ? 'On' : 'Off'} on={st.chime} onChange={(on) => save({ chime: +on }, { chime: on })} />
    </SettingRow>
  );
}

function ScrollRows({ st }) {
  const listed = EVERY.some(([s]) => s === st.infoEvery);
  return (
    <>
      <SettingRow icon="repeat" title="Info scroll" note="How often the date and the day's reminders scroll by">
        <Select label="Info scroll" value={String(st.infoEvery)} onChange={(v) => save({ infoEvery: +v })}>
          {!listed && <option value={String(st.infoEvery)}>Every {st.infoEvery} s</option>}
          {EVERY.map(([s, words]) => (
            <option value={String(s)}>Every {words}</option>
          ))}
        </Select>
      </SettingRow>
      <SettingRow icon="hand" title="Welcome text" note="Scrolls once when the clock starts. Letters, digits and plain signs only.">
        <Welcome value={st.welcome} />
      </SettingRow>
    </>
  );
}

// Runs `take` when `value` changes after the first draw, not at the first
// draw. A box filled from the value is right then already, and an effect
// at the first draw runs a frame late, so it would wipe text typed at once.
function useChanged(value, take) {
  const last = useRef(value);
  useEffect(() => {
    if (last.current === value) return;
    last.current = value;
    take();
  }, [value]);
}

// The welcome text, kept to what the clock can show as it is typed.
function Welcome({ value }) {
  const [text, setText] = useState(value);
  const [busy, setBusy] = useState(false);
  useChanged(value, () => setText(value));
  async function submit(e) {
    e.preventDefault();
    setBusy(true);
    if (await save({ welcome: text })) say('Welcome text saved.');
    setBusy(false);
  }
  return (
    <form onSubmit={submit} class="grid gap-1">
      <div class="flex gap-2">
        <input
          aria-label="Welcome text"
          class={INPUT}
          value={text}
          maxLength={WELCOME_MAX}
          autocomplete="off"
          onInput={(e) => {
            // The box shows what is kept at once, even when the filter
            // drops the last key, which would leave the text as it was.
            const kept = welcomeText(e.currentTarget.value);
            e.currentTarget.value = kept;
            setText(kept);
          }}
        />
        <Button type="submit" busy={busy} disabled={text === value}>
          Save
        </Button>
      </div>
      <span class="num text-right text-xs text-muted" aria-label="Characters used">
        {text.length} / {WELCOME_MAX}
      </span>
    </form>
  );
}

// A number typed as text, or null for an empty box. NaN for anything else.
const typed = (v) => (v.trim() === '' ? null : Number(v.trim()));
// Up to 2 decimals, about 1 km, as the clock keeps it. Enough for the sun
// times, and no closer home position goes over the Wi-Fi.
const two = (n) => String(Math.round(n * 100) / 100);
const shownPlace = (n) => (n == null ? '' : String(n));

function PlaceRows({ st }) {
  const [lat, setLat] = useState(shownPlace(st.lat));
  const [lon, setLon] = useState(shownPlace(st.lon));
  const [error, setError] = useState('');
  const [busy, setBusy] = useState(false);
  useChanged(`${st.lat} ${st.lon}`, () => {
    setLat(shownPlace(st.lat));
    setLon(shownPlace(st.lon));
  });
  async function submit(e) {
    e.preventDefault();
    const [a, o] = [typed(lat), typed(lon)];
    let why = '';
    if (a === null || o === null) why = 'Type both, or clear both.';
    else if (!(a >= -90 && a <= 90)) why = 'Latitude is a number from -90 to 90.';
    else if (!(o >= -180 && o <= 180)) why = 'Longitude is a number from -180 to 180.';
    setError(why);
    if (why) return;
    setBusy(true);
    if (await save({ lat: two(a), lon: two(o) }, { lat: +two(a), lon: +two(o) })) say('Place saved.');
    setBusy(false);
  }
  async function clear() {
    setError('');
    if (await save({ lat: '', lon: '' }, { lat: null, lon: null })) {
      setLat('');
      setLon('');
      say('Place cleared.');
    }
  }
  const box = (label, value, set, hint) => (
    <label class="grid gap-1">
      <span class="label">{label}</span>
      <input aria-label={label} class={`${INPUT} num`} inputmode="decimal" autocomplete="off" placeholder={hint} value={value} onInput={(e) => set(e.currentTarget.value)} />
    </label>
  );
  return (
    <SettingRow icon="locate" title="Place for sun times" note="For sunrise and sunset. Type it in degrees, such as 17.39 and 78.49. The browser cannot share this phone's place with a page on plain http, so it has to be typed.">
      <form onSubmit={submit} class="grid gap-4">
        <div class="grid grid-cols-2 gap-2">
          {box('Latitude', lat, setLat, '17.39')}
          {box('Longitude', lon, setLon, '78.49')}
        </div>
        {error && <p class="text-sm text-bad">{error}</p>}
        <div class="flex flex-wrap gap-2">
          <Button type="submit" icon="map-pin" busy={busy}>
            Save place
          </Button>
          <Button kind="secondary" icon="eraser" onClick={clear} disabled={st.lat == null && !lat && !lon}>
            Clear
          </Button>
        </div>
      </form>
    </SettingRow>
  );
}

function PowerRows({ st }) {
  const [asking, setAsking] = useState(false);
  const turn = (on) => (on ? setAsking(true) : save({ saving: 0 }, { saving: false }));
  // Home Assistant needs the Wi-Fi, so the clock keeps power saving off
  // while it is on. Turning it off still works.
  const held = st.ha && !st.saving;
  return (
    <>
      <SettingRow
        icon="leaf"
        title="Power saving"
        note={held ? 'Stays off while Home Assistant is on. Turn Home Assistant off to use it.' : 'Wi-Fi stays off. When there is no GPS time, it wakes every 30 min to get the time. Hold the button for 5 s to wake it for 10 min.'}
      >
        <Switch label="Power saving" text={st.saving ? 'On' : 'Off'} on={st.saving} onChange={turn} disabled={held} />
      </SettingRow>
      {asking && (
        <Ask
          title="Turn on power saving?"
          text="The clock turns its Wi-Fi off, so this page loses it. To reach it again, hold the clock's button for 5 s. Its Wi-Fi then stays on for 10 min."
          no="Not now"
          yes="Turn on"
          onYes={() => save({ saving: 1 }, { saving: true })}
          onClose={() => setAsking(false)}
        />
      )}
    </>
  );
}

// What the link to Home Assistant is doing: the chip's tone and word, and
// the words after it.
const HA_STATE = {
  off: ['off', 'Off', 'Home Assistant does not see the clock'],
  nowifi: ['warn', 'No Wi-Fi', 'The clock is not on the Wi-Fi'],
  connecting: ['accent', 'Connecting', 'Connecting to the broker'],
  waiting: ['warn', 'Waiting', ''],
  online: ['good', 'Online', 'Connected to the broker'],
};
// While it is on and not online, the state is read again this often.
const HA_EVERY_MS = 5000;
// The port when the box is left empty.
const HA_PORT = LIMITS.haPort;
// What the clock takes: a broker is a name or an IPv4 address, the user and
// the password are plain ASCII. Each is up to HA_MAX characters.
const HA_MAX = LIMITS.haTextMax;
const BROKER = /^[A-Za-z0-9._-]*$/;
const PLAIN = /^[\x20-\x7E]*$/;
const NOT_PLAIN = 'Use plain letters, digits and signs only.';

// Home Assistant, read when the group opens.
function HaRows({ st, again }) {
  const { data: h, error } = ha.use();
  // On and not online yet: read it again, so the state moves. Leaving the
  // group stops it.
  const moving = !!h?.on && h.state !== 'online' && h.state !== 'off';
  useEffect(() => {
    if (!moving) return;
    const t = setInterval(ha.read, HA_EVERY_MS);
    return () => clearInterval(t);
  }, [moving]);
  if (!h) return error ? <Unread what="Home Assistant details" again={ha.read} /> : <Loading />;
  return <HaForm h={h} st={st} again={again} />;
}

// The switch goes to the clock at once. The broker and the login go with
// Save, only the boxes changed. The saved password never comes to the page,
// so its box starts empty, and empty keeps it.
function HaForm({ h, st, again }) {
  const [host, setHost] = useState(h.host);
  const [port, setPort] = useState(String(h.port));
  const [user, setUser] = useState(h.user);
  const [pass, setPass] = useState('');
  const [noPass, setNoPass] = useState(false);
  const [errors, setErrors] = useState({});
  const [busy, setBusy] = useState(false);
  const [asking, setAsking] = useState(false);
  // The switch as tapped, until the clock's answer is read.
  const [turning, setTurning] = useState(null);
  const hostBox = useRef();
  useChanged(JSON.stringify([h.host, h.port, h.user]), () => {
    setHost(h.host);
    setPort(String(h.port));
    setUser(h.user);
  });
  const portText = port.trim();
  const portNum = portText === '' ? HA_PORT : /^\d{1,5}$/.test(portText) ? Number(portText) : NaN;

  // The boxes that differ from what the clock has. A typed password always
  // does, as the saved one is not known.
  const fields = () => {
    const f = {};
    if (host.trim() !== h.host) f.host = host.trim();
    if (portNum !== h.port) f.port = String(portNum);
    if (user !== h.user) f.user = user;
    if (noPass) f.password = '';
    else if (pass) f.password = pass;
    return f;
  };
  const changed = Object.keys(fields()).length > 0;
  // The clock gives the saved password to a new broker only when it is typed
  // again, so a changed address cannot carry it off to another machine.
  const passAgain = host.trim() !== h.host && h.password && !noPass && !pass;

  // Sends the fields, then reads Home Assistant again. True when the clock
  // took them. Its answer, or its reason, shows as a note.
  async function post(f) {
    setBusy(true);
    const took = await act('/api/ha', f, true);
    if (took) {
      setPass('');
      setNoPass(false);
      await ha.read();
    }
    setBusy(false);
    return took;
  }
  // Checks the boxes, then sends the ones changed and `more`, such as on.
  function send(more = {}) {
    const why = {};
    if (!BROKER.test(host.trim())) why.host = 'Use letters, digits, dots, dashes and underscores only.';
    if (!(portNum >= 1 && portNum <= 65535)) why.port = 'The port is a number from 1 to 65535.';
    if (!PLAIN.test(user)) why.user = NOT_PLAIN;
    if (!PLAIN.test(pass)) why.pass = NOT_PLAIN;
    if (passAgain) why.pass = 'Type the password again for the new broker, or tick No password.';
    setErrors(why);
    if (Object.keys(why).length) return false;
    return post({ ...fields(), ...more });
  }
  // Turning on takes the boxes changed with it, so a broker typed and not
  // saved yet is used. Turning off sends only that. Home Assistant on turns
  // power saving off on the clock, so the settings are read again.
  async function switchTo(on) {
    setTurning(on);
    const took = on ? await send({ on: 1 }) : await post({ on: 0 });
    setTurning(null);
    if (took) again();
  }
  function turn(on) {
    if (!on) return switchTo(false);
    if (!host.trim()) {
      setErrors({ host: 'Set the broker first.' });
      hostBox.current?.focus();
      return;
    }
    if (st.saving) setAsking(true);
    else switchTo(true);
  }
  function submit(e) {
    e.preventDefault();
    send();
  }

  const box = (label, key, value, set, more, wrap = '') => (
    <label class={`grid min-w-0 gap-1 ${wrap}`}>
      <span class="label">{label}</span>
      <input
        aria-label={label}
        class={INPUT}
        value={value}
        maxLength={HA_MAX}
        autocomplete="off"
        autocapitalize="none"
        autocorrect={false}
        spellcheck={false}
        onInput={(e) => {
          set(e.currentTarget.value);
          setErrors({ ...errors, [key]: '' });
        }}
        {...more}
      />
    </label>
  );
  const wrong = (...keys) => keys.map((k) => errors[k] && <p class="text-sm text-bad">{errors[k]}</p>);
  const [tone, word, words] = HA_STATE[h.state] ?? ['off', h.state, ''];
  const on = turning ?? h.on;
  return (
    <>
      <form onSubmit={submit} class="grid">
        <div class="mb-4 grid gap-2">
          {/* A status, so a screen reader says when it moves. */}
          <p role="status" aria-label="Home Assistant state" class="flex flex-wrap items-center gap-2 text-sm text-muted">
            <Chip tone={tone}>{word}</Chip>
            {h.state === 'waiting' ? (h.retry > 0 ? `Next try in ${h.retry} s` : 'Next try soon') : words}
          </p>
          {h.on && h.error && <Banner>{h.error}</Banner>}
        </div>
        <SettingRow icon="house" title="Home Assistant" note={`Home Assistant finds the clock by itself (MQTT discovery). It shows as GPS Clock, device id ${h.device}.`}>
          <Switch label="Home Assistant" text={on ? 'On' : 'Off'} on={on} onChange={turn} />
        </SettingRow>
        <SettingRow icon="globe" title="Broker" note="The MQTT broker Home Assistant uses, such as its Mosquitto add-on">
          <div class="grid gap-1">
            {/* The port goes under the address when the text is large, so a whole IP address shows */}
            <div class="flex flex-wrap gap-2">
              {box('Address', 'host', host, setHost, { ref: hostBox, placeholder: '192.168.1.20' }, 'flex-[1_1_13rem]')}
              {box('Port', 'port', port, setPort, { inputmode: 'numeric', maxLength: 5, placeholder: String(HA_PORT) }, 'flex-[0_0_6rem]')}
            </div>
            {wrong('host', 'port')}
          </div>
        </SettingRow>
        <SettingRow icon="key-round" title="Login" note="The user and password set on the broker. Leave them empty if it needs none.">
          <div class="grid gap-2">
            {box('User', 'user', user, setUser)}
            {box('Password', 'pass', pass, setPass, {
              type: 'password',
              autocomplete: 'new-password',
              disabled: noPass,
              placeholder: noPass ? 'Save clears the password' : passAgain ? 'Type it again for the new broker' : h.password ? 'Saved. Empty keeps it.' : 'None saved',
            })}
            {wrong('user', 'pass')}
            {h.password && (
              <label class="flex min-h-11 items-center gap-3 text-sm">
                <input
                  type="checkbox"
                  class="size-5 accent-accent"
                  checked={noPass}
                  onChange={(e) => {
                    setNoPass(e.currentTarget.checked);
                    setPass('');
                  }}
                />
                No password
              </label>
            )}
          </div>
        </SettingRow>
        <div class="mt-4 flex justify-end">
          <Button type="submit" busy={busy} disabled={!changed}>
            Save
          </Button>
        </div>
      </form>
      {asking && (
        <Ask
          title="Turn on Home Assistant?"
          text="Power saving goes off, so the clock keeps its Wi-Fi on for Home Assistant."
          no="Not now"
          yes="Turn on"
          onYes={() => switchTo(true)}
          onClose={() => setAsking(false)}
        />
      )}
    </>
  );
}
