// Settings: the time zone and the clock's look, the brightness, the chime,
// the info scroll, the welcome text, the place for the sun times and power
// saving. A switch, a choice or a slider goes to the clock at once and is
// drawn at once. A refusal puts back what the clock has. Typed text has its
// own Save button.
import { useEffect, useRef, useState } from 'preact/hooks';
import { save, useSettings } from '../data/reads.js';
import { say } from '../data/act.js';
import { hour, WELCOME_MAX, welcomeText } from '../data/format.js';
import { phoneZone, ZONE_NAMES, ZONES } from '../data/zone.js';
import { Ask, Banner, Button, Card, Icon, INPUT, Loading, Modal, Segmented, Select, SettingRow, Slider, Switch, Unread, useQuiet } from '../ui/kit.jsx';

export function Settings() {
  const { settings: st, error, again } = useSettings();
  if (!st) return <Card>{error ? <Unread what="settings" again={again} /> : <Loading />}</Card>;
  return (
    <div class="grid grid-cols-1 gap-4">
      <TimeCard st={st} />
      <BrightnessCard st={st} />
      <ScrollCard st={st} />
      <PlaceCard st={st} />
      <PowerCard st={st} />
    </div>
  );
}

// A zone with its rule, as the clock takes them: both together.
const saveZone = (zone) => save({ zone, rule: ZONES[zone] });

// A zone name to read: America/New_York as America / New York.
const zoneWords = (z) => z.replace(/_/g, ' ').replace(/\//g, ' / ');

function TimeCard({ st }) {
  const [picking, setPicking] = useState(false);
  // A clock whose zone came from its build settings has none named. The
  // phone's zone stands in, if the list has it, until it is saved.
  const phone = phoneZone();
  const fromBuild = st.zone === '';
  const shown = fromBuild ? phone : st.zone;
  const H24 = ['12 hour', '24 hour'];
  return (
    <Card title="Time">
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
      <SettingRow title="Time zone" note={fromBuild ? 'Not saved yet' : 'Summer time is included'}>
        <button type="button" aria-label="Time zone" onClick={() => setPicking(true)} class={`${INPUT} flex items-center justify-between gap-2 text-left`}>
          <span class="truncate">{shown ? zoneWords(shown) : 'Pick a zone'}</span>
          <Icon name="search" class="text-muted" />
        </button>
      </SettingRow>
      <SettingRow title="Clock face">
        <Segmented label="Clock face" options={H24} value={H24[+st.h24]} onChange={(o) => save({ h24: H24.indexOf(o) }, { h24: o === H24[1] })} />
      </SettingRow>
      {picking && <ZonePicker now={shown} onClose={() => setPicking(false)} />}
    </Card>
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
  sun: 'Dims from sunset to sunrise. Needs the place below.',
  hours: 'Dims in the night hours.',
  ldr: 'Follows the light sensor.',
};
const HOURS = Array.from({ length: 24 }, (_, h) => h);

function BrightnessCard({ st }) {
  const mode = Object.keys(MODES).find((k) => MODES[k] === st.briMode) ?? 'Sun';
  const noPlace = st.briMode === 'sun' && st.lat == null;
  return (
    <Card title="Brightness">
      <SettingRow title="Dim by" note={noPlace ? 'Set the place below. Without it the clock cannot tell sunset.' : MODE_NOTE[st.briMode]} warn={noPlace}>
        <Segmented label="Dim by" options={Object.keys(MODES)} value={mode} onChange={(o) => save({ briMode: MODES[o] })} />
      </SettingRow>
      <SettingRow title="Day brightness" note="0 is the lowest, 15 the highest">
        <Level label="Day brightness" value={st.dayBri} field="dayBri" />
      </SettingRow>
      <SettingRow title="Night brightness" note="0 is the lowest, 15 the highest">
        <Level label="Night brightness" value={st.nightBri} field="nightBri" />
      </SettingRow>
      <SettingRow title="Night hours" note="For Hours, and the quiet hours of the chime">
        <div class="grid grid-cols-2 gap-2">
          <HourPick label="Night from" short="From" value={st.nightFrom} field="nightFrom" h24={st.h24} />
          <HourPick label="Night to" short="To" value={st.nightTo} field="nightTo" h24={st.h24} />
        </div>
      </SettingRow>
    </Card>
  );
}

// A brightness, 0 to 15, as a slider. It is sent once the finger stops.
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
        max={15}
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

function ScrollCard({ st }) {
  const quiet = `${hour(st.nightFrom, st.h24)} to ${hour(st.nightTo, st.h24)}`;
  const listed = EVERY.some(([s]) => s === st.infoEvery);
  return (
    <Card title="Chime and scroll">
      <SettingRow title="Hourly chime" note={`A short beep on the hour. Quiet in the night hours, ${quiet}.`}>
        <Switch label="Hourly chime" text={st.chime ? 'On' : 'Off'} on={st.chime} onChange={(on) => save({ chime: +on }, { chime: on })} />
      </SettingRow>
      <SettingRow title="Info scroll" note="How often the date and the day's reminders scroll by">
        <Select label="Info scroll" value={String(st.infoEvery)} onChange={(v) => save({ infoEvery: +v })}>
          {!listed && <option value={String(st.infoEvery)}>Every {st.infoEvery} s</option>}
          {EVERY.map(([s, words]) => (
            <option value={String(s)}>Every {words}</option>
          ))}
        </Select>
      </SettingRow>
      <SettingRow title="Welcome text" note="Scrolls once when the clock starts. Letters, digits and plain signs only.">
        <Welcome value={st.welcome} />
      </SettingRow>
    </Card>
  );
}

// The welcome text, kept to what the clock can show as it is typed.
function Welcome({ value }) {
  const [text, setText] = useState(value);
  const [busy, setBusy] = useState(false);
  useEffect(() => setText(value), [value]);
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
// Up to 4 decimals, as the clock takes it.
const four = (n) => String(Math.round(n * 1e4) / 1e4);
const shownPlace = (n) => (n == null ? '' : String(n));

function PlaceCard({ st }) {
  const [lat, setLat] = useState(shownPlace(st.lat));
  const [lon, setLon] = useState(shownPlace(st.lon));
  const [error, setError] = useState('');
  const [busy, setBusy] = useState(false);
  useEffect(() => {
    setLat(shownPlace(st.lat));
    setLon(shownPlace(st.lon));
  }, [st.lat, st.lon]);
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
    if (await save({ lat: four(a), lon: four(o) }, { lat: +four(a), lon: +four(o) })) say('Place saved.');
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
    <Card title="Place for sun times">
      <form onSubmit={submit} class="grid gap-4">
        <p class="text-sm text-muted">For sunrise and sunset. Type it in degrees, such as 17.385 and 78.4867. The browser cannot share this phone's place with a page on plain http, so it has to be typed.</p>
        <div class="grid grid-cols-2 gap-2">
          {box('Latitude', lat, setLat, '17.385')}
          {box('Longitude', lon, setLon, '78.4867')}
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
    </Card>
  );
}

function PowerCard({ st }) {
  const [asking, setAsking] = useState(false);
  const turn = (on) => (on ? setAsking(true) : save({ saving: 0 }, { saving: false }));
  return (
    <Card>
      <SettingRow title="Power saving" note="Wi-Fi stays off. When there is no GPS time, it wakes every 30 min to get the time. Hold the button for 5 s to wake it for 10 min.">
        <Switch label="Power saving" text={st.saving ? 'On' : 'Off'} on={st.saving} onChange={turn} />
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
    </Card>
  );
}
