// System: the firmware and its update, the chip, its memory and sensors,
// the GPS, signing in and out, a new PIN, and a restart. The hardware
// facts are read when the screen opens and again every 5 s while it shows.
import { useEffect, useRef, useState } from 'preact/hooks';
import { changePin, checkSignIn, pinAsked, signedIn, state } from '../data/clock.js';
import { restart, say, signOut } from '../data/act.js';
import { checkFirmware, sendFirmware } from '../data/firmware.js';
import { system } from '../data/reads.js';
import { BOARDS, count, duration, kb, size } from '../data/format.js';
import LIMITS from '../data/limits.json';
import { Ask, Banner, Bar, Button, Card, FactRows, Modal, SettingRow, StatusHead, Unread } from '../ui/kit.jsx';
import { Bone, BoneFacts, BoneHead, Bones } from '../ui/bones.jsx';
import { Field, PinInput } from '../ui/fields.jsx';

const EVERY_MS = 5000;

function updateNote(h, ringing) {
  if (h?.trial) return 'Wait until the new firmware is kept.';
  if (ringing) return 'An alarm is ringing. Stop it first.';
  return 'Send the .bin file of a release for this board.';
}

export function System() {
  const s = state.value;
  const { data: h, error } = system.use();
  const [asking, setAsking] = useState(false);
  const [pinForm, setPinForm] = useState(false);
  // While the clock restarts: its up time before, to see it come back, and
  // its version before a firmware update.
  const [away, setAway] = useState(null);
  // The firmware file chosen: { file, check, error, open }. check is null
  // while the file is read.
  const [update, setUpdate] = useState(null);
  // While a file is sent: how much, from 0 to 1.
  const [sent, setSent] = useState(null);
  const picker = useRef();
  const esp32 = !!h?.slot;
  // The clock refuses a file while an alarm rings: the upload holds everything else
  const ringing = s.ring === 'ringing';
  useEffect(() => {
    if (away !== null && s.up < away.up) {
      setAway(null);
      if (away.ver && s.ver !== away.ver) {
        // The new firmware brings its own page
        say(`The clock is back with version ${s.ver}. Its page loads now.`);
        setTimeout(() => location.reload(), 2000);
      } else {
        say('The clock is back.');
      }
    }
  }, [s.up]);
  useEffect(() => {
    const t = setInterval(system.read, EVERY_MS);
    return () => clearInterval(t);
  }, []);
  const restartNow = async () => {
    if (await restart()) setAway({ up: s.up });
  };
  async function choose(e) {
    const file = e.currentTarget.files?.[0];
    e.currentTarget.value = ''; // so the same file can be chosen again
    if (!file) return;
    setUpdate({ file, check: null, error: null, open: true });
    const bytes = new Uint8Array(await file.arrayBuffer());
    setUpdate({ file, check: checkFirmware(bytes, s.board, esp32, h.updateMax), error: null, open: true });
  }
  async function send() {
    const u = { ...update, error: null };
    if (ringing) {
      setUpdate({ ...u, error: 'An alarm is ringing. Stop it, then press Update again.' });
      return;
    }
    setUpdate(u);
    if (!(await checkSignIn())) {
      pinAsked.value = true;
      setUpdate({ ...u, error: 'Sign in with the PIN, then press Update again.' });
      return;
    }
    setSent(0);
    try {
      const words = await sendFirmware(u.file, esp32, setSent);
      setUpdate(null);
      say(words);
      setAway({ up: s.up, ver: s.ver });
    } catch (e) {
      setUpdate({ ...u, error: e.message, open: true });
    }
    setSent(null);
  }
  return (
    <div class="grid grid-cols-1 gap-4 md:grid-cols-2">
      <Card title="Firmware" icon="hard-drive">
        <StatusHead icon="cpu" title={`Version ${s.ver}`} sub={BOARDS[s.board] ?? s.board} />
        {away !== null && <p class="mt-4 text-sm font-semibold text-accent-ink">Restarting. This page waits for the clock.</p>}
        {h?.trial && (
          <div class="mt-4">
            <Banner icon="hourglass">On trial. The clock keeps this firmware once it has been on the Wi-Fi for 10 seconds.</Banner>
          </div>
        )}
        {h?.rolledBack && !h.trial && (
          <div class="mt-4">
            <Banner tone="off" icon="undo-2">
              The last update did not pass its trial, so the clock went back to this firmware.
            </Banner>
          </div>
        )}
        <div class="mt-4">
          <FactRows
            rows={[
              ['Board', s.board],
              ['Up for', duration(s.up)],
              ['Last start', h ? said(h.reset) : '---'],
              ...(esp32 ? [['App slot', h.slot]] : []),
              ['Arduino core', h?.core],
              ['SDK', h?.sdk],
            ]}
          />
        </div>
        <div class="mt-4">
          <SettingRow icon="upload" title="Update" note={updateNote(h, ringing)}>
            <Button kind="secondary" icon="upload" disabled={!h?.updateMax || h.trial || ringing || sent !== null} onClick={() => picker.current.click()}>
              Choose file
            </Button>
          </SettingRow>
          {sent !== null && !update?.open && <Meter label="Sending the firmware" used={sent} total={1} words={`${Math.round(sent * 100)}%`} />}
        </div>
        <input ref={picker} type="file" accept=".bin" class="hidden" aria-label="Firmware file" onChange={choose} />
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
            {h.saveFailing && (
              <div class="mb-4">
                <Banner>The last settings save failed. The clock tries again every minute.</Banner>
              </div>
            )}
            {h.heapSize ? <Meter label="Heap" used={h.heapSize - h.heap} total={h.heapSize} words={`${kb(h.heap)} free of ${kb(h.heapSize)}`} /> : null}
            {h.psram ? <Meter label="PSRAM" used={h.psram - h.psramFree} total={h.psram} words={`${size(h.psramFree)} free of ${size(h.psram)}`} /> : null}
            <Meter label="Firmware space" used={h.app} total={h.appSlot} words={`${size(h.app)} of ${size(h.appSlot)}`} />
            <FactRows
              rows={[
                ['Free heap', kb(h.heap)],
                ...(h.heapMin == null ? [] : [['Lowest free heap', kb(h.heapMin)]]),
                ['Largest free block', kb(h.heapBlock)],
                ['Lowest free loop stack', `${count(h.stackMin)} of ${count(h.stackSize)} bytes`],
                ['Failed settings saves', h.saveFailures ? count(h.saveFailures) : 'None'],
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
            <p class="text-sm">The pins the clock uses, and a way to move them, are on the Hardware screen.</p>
            <Button kind="secondary" icon="cable" class="mt-4 w-full" onClick={() => (location.hash = 'hardware')}>
              Open Hardware
            </Button>
          </Card>
        </>
      ) : (
        // One card with a retry when the facts could not be read, or grey
        // shapes while they are.
        error ? (
          <Card title="Hardware" icon="microchip">
            <Unread what="hardware facts" again={system.read} />
          </Card>
        ) : (
          <Bones label="Loading hardware facts" class="grid">
            <Card title="Hardware" icon="microchip">
              <BoneFacts n={4} />
            </Card>
          </Bones>
        )
      )}
      <Card title="Access" icon="lock" class="md:col-span-2">
        <SettingRow
          icon={signedIn.value ? 'lock-open' : 'lock'}
          title={signedIn.value ? 'Signed in' : 'Sign in'}
          note={signedIn.value ? 'This browser can change the clock.' : `Changes need the ${LIMITS.pinDigits} digit PIN.`}
        >
          {signedIn.value ? (
            <Button kind="secondary" icon="lock" onClick={signOut}>
              Sign out
            </Button>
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
      {update?.open && (
        <UpdateForm update={update} esp32={esp32} max={h?.updateMax} sent={sent} onSend={send} onAgain={() => picker.current.click()} onClose={() => (sent === null ? setUpdate(null) : setUpdate({ ...update, open: false }))} />
      )}
      {asking && <Ask title="Restart the clock?" text="The display goes dark for a moment. This page waits for the clock to come back." no="Not now" yes="Restart" onYes={restartNow} onClose={() => setAsking(false)} />}
    </div>
  );
}

// The system screen while the clock's first state is on its way.
export function SystemBones({ label }) {
  return (
    <Bones label={label} class="grid grid-cols-1 gap-4 md:grid-cols-2">
      <Card title="Firmware" icon="hard-drive">
        <BoneHead />
        <div class="mt-4">
          <BoneFacts n={5} from={1} />
        </div>
      </Card>
      <Card title="Hardware" icon="microchip">
        <BoneFacts n={4} />
      </Card>
    </Bones>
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

// The firmware file chosen: what the page found in it, then Update, then
// how much is sent. Closed while it is sent, the card shows the progress.
function UpdateForm({ update, esp32, max, sent, onSend, onAgain, onClose }) {
  const { file, check, error } = update;
  const fine = check && !check.problem;
  return (
    <Modal
      title="Update firmware"
      cancel={sent === null ? 'Cancel' : 'Hide'}
      onClose={onClose}
      actions={
        fine ? (
          <Button icon="upload" busy={sent !== null} onClick={onSend}>
            Update
          </Button>
        ) : (
          <Button kind="secondary" disabled={!check} onClick={onAgain}>
            Choose another file
          </Button>
        )
      }
    >
      <FactRows rows={[['File', file.name], ['Size', `${size(file.size)} of ${size(max)}`], ...(fine ? [['Version', check.version]] : [])]} />
      {!check && <Bone class="h-10 w-full" />}
      {check?.problem && <Banner tone="bad">{check.problem}</Banner>}
      {error && <Banner tone="bad">{error}</Banner>}
      {fine && sent === null && (
        <p class="text-sm">
          {esp32
            ? 'The clock writes it, then restarts into it. If it does not join your Wi-Fi within 10 minutes, the old firmware comes back by itself.'
            : 'The clock writes it, then restarts into it. The D1 mini cannot go back by itself: if the new firmware does not start, flash it again over USB.'}
        </p>
      )}
      {sent !== null && (
        <div class="grid gap-2">
          <Meter label="Sent" used={sent} total={1} words={`${Math.round(sent * 100)}%`} />
          <p class="text-sm text-muted">Keep this page open. The clock's display shows a bar while it writes.</p>
        </div>
      )}
    </Modal>
  );
}

// The old PIN, then a new PIN typed twice. The clock ends the session, so
// the page asks for the new PIN at once. A refusal shows in the form.
function PinForm({ onClose }) {
  const [old, setOld] = useState('');
  const [pin, setPin] = useState('');
  const [again, setAgain] = useState('');
  const [error, setError] = useState('');
  const [busy, setBusy] = useState(false);
  async function submit(e) {
    e.preventDefault();
    if (old.length !== LIMITS.pinDigits) return setError(`The old PIN is ${LIMITS.pinDigits} digits.`);
    if (pin.length !== LIMITS.pinDigits) return setError(`A PIN is ${LIMITS.pinDigits} digits.`);
    if (pin !== again) return setError('The two PINs are not the same.');
    setError('');
    setBusy(true);
    // Sent, never drawn: the page keeps no copy of the PIN.
    try {
      say(await changePin(old, pin));
      onClose();
      pinAsked.value = true;
    } catch (x) {
      setError(x.message);
      setBusy(false);
    }
  }
  const box = (label, value, set, isNew) => (
    <Field label={label}>
      <PinInput label={label} value={value} onChange={set} isNew={isNew} />
    </Field>
  );
  return (
    <Modal title="Change PIN" onClose={onClose}>
      <form onSubmit={submit} class="grid gap-4">
        <div class="grid grid-cols-2 gap-2">{box('Old PIN', old, setOld)}</div>
        <div class="grid grid-cols-2 gap-2">
          {box('New PIN', pin, setPin, true)}
          {box('New PIN again', again, setAgain, true)}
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
