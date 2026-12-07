// System: the firmware, the chip, its memory and sensors, the GPS, the
// wiring, signing in, a new PIN, and a restart. The hardware facts are read
// when the screen opens and again every 5 s while it shows.
import { useEffect, useState } from 'preact/hooks';
import { pinAsked, signedIn, state } from '../data/clock.js';
import { act, say } from '../data/act.js';
import { system } from '../data/reads.js';
import { BOARDS, count, duration, kb, pinText, size } from '../data/format.js';
import { Ask, Bar, Button, Card, Chip, FactRows, INPUT, Loading, Modal, SettingRow, StatusHead, Unread } from '../ui/kit.jsx';

const EVERY_MS = 5000;

export function System() {
  const s = state.value;
  const { data: h, error } = system.use();
  const [asking, setAsking] = useState(false);
  const [pinForm, setPinForm] = useState(false);
  // While the clock restarts: its up time before, to see it come back.
  const [away, setAway] = useState(null);
  useEffect(() => {
    if (away !== null && s.up < away) {
      setAway(null);
      say('The clock is back.');
    }
  }, [s.up]);
  useEffect(() => {
    const t = setInterval(system.read, EVERY_MS);
    return () => clearInterval(t);
  }, []);
  const restart = async () => {
    if (await act('/api/reboot', {}, true)) setAway(s.up);
  };
  return (
    <div class="grid grid-cols-1 gap-4 md:grid-cols-2">
      <Card title="Firmware" icon="hard-drive">
        <StatusHead icon="cpu" title={`Version ${s.ver}`} sub={BOARDS[s.board] ?? s.board} />
        {away !== null && <p class="mt-4 text-sm font-semibold text-accent-ink">Restarting. This page waits for the clock.</p>}
        <div class="mt-4">
          <FactRows
            rows={[
              ['Board', s.board],
              ['Up for', duration(s.up)],
              ['Last start', h ? said(h.reset) : '---'],
              ['Arduino core', h?.core],
              ['SDK', h?.sdk],
            ]}
          />
        </div>
      </Card>
      {h ? (
        <>
          <Card title="Chip" icon="microchip">
            <FactRows
              rows={[
                ['Model', h.rev ? `${h.chip}, revision ${h.rev}` : h.chip],
                ['Processor', `${h.cores} ${h.cores === 1 ? 'core' : 'cores'} at ${h.mhz} MHz`],
                ['Flash', `${size(h.flash)} at ${h.flashMhz} MHz`],
                ['PSRAM', h.psram ? size(h.psram) : 'None'],
                ['Wi-Fi MAC', h.mac],
              ]}
            />
          </Card>
          <Card title="Memory" icon="memory-stick">
            {h.heapSize ? <Meter label="Heap" used={h.heapSize - h.heap} total={h.heapSize} words={`${kb(h.heap)} free of ${kb(h.heapSize)}`} /> : null}
            {h.psram ? <Meter label="PSRAM" used={h.psram - h.psramFree} total={h.psram} words={`${size(h.psramFree)} free of ${size(h.psram)}`} /> : null}
            <Meter label="Firmware space" used={h.app} total={h.appSlot} words={`${size(h.app)} of ${size(h.appSlot)}`} />
            <FactRows
              rows={[
                ['Free heap', kb(h.heap)],
                ...(h.heapMin == null ? [] : [['Lowest free heap', kb(h.heapMin)]]),
                ['Largest free block', kb(h.heapBlock)],
              ]}
            />
          </Card>
          <Card title="Sensors" icon="thermometer">
            <FactRows rows={[['Chip temperature', h.temp == null ? 'No sensor on this chip' : `${h.temp.toFixed(1)} °C`]]} />
            {h.light == null ? (
              <FactRows rows={[['Light sensor', 'Not fitted']]} />
            ) : (
              <Meter label="Light sensor" used={h.light} total={h.lightMax} words={`${h.light} of ${h.lightMax}`} />
            )}
          </Card>
          <Card title="GPS" icon="satellite">
            <FactRows
              rows={[
                ['Serial speed', `${h.gpsBaud} baud`],
                ['Satellites', `${s.gps.used} used of ${s.gps.seen} seen`],
                ['Position fix', s.gps.fix ? 'Yes' : 'No'],
                ['Characters read', count(h.gpsChars)],
                ['Good sentences', count(h.gpsGood)],
                ['Bad checksums', count(h.gpsBad)],
              ]}
            />
          </Card>
          <Card title="Wiring" icon="cable">
            <FactRows
              rows={[
                ['Matrix DIN', pinText(h.pins.din, s.board)],
                ['Matrix CLK', pinText(h.pins.clk, s.board)],
                ['Matrix CS', pinText(h.pins.cs, s.board)],
                ['Matrix modules', String(h.modules)],
                ['GPS TX wire', pinText(h.pins.gpsRx, s.board)],
                ['Button', pinText(h.pins.button, s.board)],
                ['Buzzer', pinText(h.pins.buzzer, s.board)],
                ['Light sensor', pinText(h.pins.ldr, s.board)],
              ]}
            />
          </Card>
        </>
      ) : (
        // One card while the facts are read, or with a retry when they
        // could not be.
        <Card title="Hardware" icon="microchip">
          {error ? <Unread what="hardware facts" again={system.read} /> : <Loading class="h-32" />}
        </Card>
      )}
      <Card title="Access" icon="lock" class="md:col-span-2">
        <SettingRow icon="lock-open" title="Sign in" note={signedIn.value ? 'This browser can change the clock.' : 'Changes need the 6 digit PIN.'}>
          {signedIn.value ? (
            <span>
              <Chip tone="good" icon="lock-open">
                Signed in
              </Chip>
            </span>
          ) : (
            <Button kind="secondary" icon="lock" onClick={() => (pinAsked.value = true)}>
              Sign in
            </Button>
          )}
        </SettingRow>
        <SettingRow icon="key-round" title="PIN" note="A new PIN signs every browser out.">
          <Button kind="secondary" onClick={() => setPinForm(true)}>
            Change PIN
          </Button>
        </SettingRow>
        <SettingRow icon="power" title="Restart" note="The clock starts again in about a second.">
          <Button kind="secondary" icon="power" onClick={() => setAsking(true)}>
            Restart
          </Button>
        </SettingRow>
      </Card>
      {pinForm && <PinForm onClose={() => setPinForm(false)} />}
      {asking && <Ask title="Restart the clock?" text="The display goes dark for a moment. This page waits for the clock to come back." no="Not now" yes="Restart" onYes={restart} onClose={() => setAsking(false)} />}
    </div>
  );
}

// The clock's words with a capital first letter: power on as Power on.
const said = (words) => (words ? words[0].toUpperCase() + words.slice(1) : '---');

// A part of a whole as a bar, its name and its words above it.
function Meter({ label, used, total, words }) {
  const pct = total > 0 ? Math.min(100, Math.max(0, (used / total) * 100)) : 0;
  return (
    <div class="grid gap-1 border-b border-line py-2 last:border-b-0">
      <div class="flex items-baseline justify-between gap-2">
        <span class="text-sm whitespace-nowrap text-muted">{label}</span>
        <span class="num truncate text-sm">{words}</span>
      </div>
      <Bar pct={pct} label={label} />
    </div>
  );
}

// A new PIN, typed twice. The clock ends the session, so the page asks for
// the new PIN at once.
function PinForm({ onClose }) {
  const [pin, setPin] = useState('');
  const [again, setAgain] = useState('');
  const [error, setError] = useState('');
  const [busy, setBusy] = useState(false);
  const digits = (v) => v.replace(/\D/g, '').slice(0, 6);
  async function submit(e) {
    e.preventDefault();
    if (pin.length !== 6) return setError('A PIN is 6 digits.');
    if (pin !== again) return setError('The two PINs are not the same.');
    setError('');
    setBusy(true);
    // Sent, never drawn: the page keeps no copy of the PIN.
    if (await act('/api/pin', { pin }, true)) {
      onClose();
      signedIn.value = false;
      pinAsked.value = true;
      return;
    }
    setBusy(false);
  }
  const box = (label, value, set) => (
    <label class="grid gap-1">
      <span class="label">{label}</span>
      <input aria-label={label} class={`${INPUT} num`} inputmode="numeric" type="password" maxLength={6} value={value} onInput={(e) => set(digits(e.currentTarget.value))} autocomplete="new-password" />
    </label>
  );
  return (
    <Modal title="Change PIN" onClose={onClose}>
      <form onSubmit={submit} class="grid gap-4">
        <div class="grid grid-cols-2 gap-2">
          {box('New PIN', pin, setPin)}
          {box('New PIN again', again, setAgain)}
        </div>
        {error && <p class="text-sm text-bad">{error}</p>}
        <Button type="submit" icon="lock" busy={busy}>
          Change PIN
        </Button>
        <p class="text-sm text-muted">Every browser signs out, this one too. Then sign in with the new PIN.</p>
      </form>
    </Modal>
  );
}
