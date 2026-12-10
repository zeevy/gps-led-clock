// The Home Assistant group of Settings: whether the clock talks to Home
// Assistant, what the link is doing, and the broker and its login. Only
// settings.jsx uses it.
import { useEffect, useRef, useState } from 'preact/hooks';
import { ha, saveHa } from '../data/reads.js';
import LIMITS from '../data/limits.json';
import { Ask, Banner, Button, Chip, INPUT, SettingRow, Switch, Unread } from '../ui/kit.jsx';
import { Bones, BoneSettings } from '../ui/bones.jsx';
import { Field, useChanged } from '../ui/fields.jsx';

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
export function HaRows({ st, again }) {
  const { data: h, error } = ha.use();
  // On and not online yet: read it again, so the state moves. Leaving the
  // group stops it.
  const moving = !!h?.on && h.state !== 'online' && h.state !== 'off';
  useEffect(() => {
    if (!moving) return;
    const t = setInterval(ha.read, HA_EVERY_MS);
    return () => clearInterval(t);
  }, [moving]);
  if (!h) {
    if (error) return <Unread what="Home Assistant details" again={ha.read} />;
    return (
      <Bones label="Loading Home Assistant details" class="grid">
        <BoneSettings n={3} />
      </Bones>
    );
  }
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
    const took = await saveHa(f);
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
    <Field label={label} class={wrap}>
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
    </Field>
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
