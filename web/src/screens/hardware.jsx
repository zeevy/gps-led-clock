// Hardware: the pins the clock runs with, and a way to move them. The clock
// reads its pins only when it starts, so Save restarts it. A wrong pin only
// blanks the matrix or stops the button, the buzzer, the GPS or the light
// sensor. The Wi-Fi and this page keep working, so it can be put right here.
import { useEffect, useState } from 'preact/hooks';
import { state } from '../data/clock.js';
import { say } from '../data/act.js';
import { pins, savePins } from '../data/reads.js';
import { pinText } from '../data/format.js';
import { Ask, Banner, Button, Card, Select, SettingRow, Unread } from '../ui/kit.jsx';
import { Bone, Bones, BoneSettings } from '../ui/bones.jsx';

// While a new firmware is on trial the pins are read again this often, so
// Save turns on once the clock keeps it.
const TRIAL_MS = 5000;

const ICONS = { din: 'cable', clk: 'cable', cs: 'cable', gps: 'satellite', button: 'hand', buzzer: 'volume-2', ldr: 'sun' };

export function Hardware() {
  const s = state.value;
  const { data: p, error } = pins.use();
  // The pins picked on this page and not saved yet, by job
  const [picked, setPicked] = useState({});
  const [asking, setAsking] = useState(false);
  // While the clock restarts: its up time before, to see it come back
  const [away, setAway] = useState(null);
  useEffect(() => {
    if (away !== null && s.up < away) {
      setAway(null);
      setPicked({});
      pins.read();
      say('The clock is back with the new pins.');
    }
  }, [s.up]);
  useEffect(() => {
    if (!p?.trial) return;
    const t = setInterval(pins.read, TRIAL_MS);
    return () => clearInterval(t);
  }, [p?.trial]);
  if (!p) {
    return error ? <Card title="Pins" icon="cable"><Unread what="pins" again={pins.read} /></Card> : <HardwareBones />;
  }
  const chosen = Object.fromEntries(p.pins.map((r) => [r.key, picked[r.key] ?? r.pin]));
  const changed = p.pins.some((r) => chosen[r.key] !== r.pin);
  const atBoard = p.pins.every((r) => chosen[r.key] === r.board);
  // The jobs on each pin. The clock refuses two jobs on one pin.
  const jobs = {};
  for (const r of p.pins) (jobs[chosen[r.key]] ??= []).push(r.name);
  const clash = Object.values(jobs).some((on) => on.length > 1);
  const pick = (key, pin) => setPicked({ ...picked, [key]: pin });
  async function save() {
    const fields = Object.fromEntries(p.pins.map((r) => [r.key, String(chosen[r.key])]));
    if (await savePins(fields)) setAway(s.up);
  }
  return (
    <div class="grid grid-cols-1 gap-4">
      <Card title="Pins" icon="cable">
        <div class="mb-4 grid grid-cols-1 gap-2">
          <Banner tone="off" icon="info">
            A wrong pin only blanks the matrix or stops the button, the buzzer, the GPS or the light sensor. The Wi-Fi and this page keep working, so you can fix it here.
          </Banner>
          {p.trial && <Banner icon="hourglass">A new firmware is on trial. Change the pins once it is kept, 10 seconds after it joins the Wi-Fi.</Banner>}
          {away !== null && <p class="text-sm font-semibold text-accent-ink">Restarting. This page waits for the clock.</p>}
        </div>
        {p.pins.map((r) => {
          const others = jobs[chosen[r.key]].filter((name) => name !== r.name);
          const note = others.length
            ? `Also used for ${others.join(' and ')}`
            : r.options.length === 1
              ? 'Fixed on this board'
              : chosen[r.key] === r.board
                ? "The board's own pin"
                : `The board's own pin is ${pinText(r.board, s.board)}`;
          return (
            <SettingRow icon={ICONS[r.key]} title={r.name} note={note} warn={others.length > 0}>
              {r.options.length === 1 ? (
                <span class="num flex h-11 items-center px-4">{pinText(r.pin, s.board)}</span>
              ) : (
                <Select label={r.name} value={chosen[r.key]} onChange={(v) => pick(r.key, Number(v))}>
                  {r.options.map((o) => (
                    <option value={o}>
                      {pinText(o, s.board)}
                      {o === r.board ? ', board pin' : ''}
                    </option>
                  ))}
                </Select>
              )}
            </SettingRow>
          );
        })}
        <SettingRow icon="microchip" title="Matrix modules" note="Set when the firmware is built">
          <span class="num flex h-11 items-center px-4">{p.modules}</span>
        </SettingRow>
        <div class="mt-4 grid grid-cols-1 gap-2 sm:flex sm:flex-wrap sm:items-center sm:justify-end">
          {changed && (
            <Button kind="quiet" onClick={() => setPicked({})}>
              Undo
            </Button>
          )}
          <Button kind="secondary" icon="undo-2" disabled={atBoard} onClick={() => setPicked(Object.fromEntries(p.pins.map((r) => [r.key, r.board])))}>
            Board pins
          </Button>
          <Button icon="power" disabled={!changed || clash || p.trial || away !== null} onClick={() => setAsking(true)}>
            Save and restart
          </Button>
        </div>
      </Card>
      {asking && (
        <Ask
          title="Save and restart?"
          text="The clock restarts with the new pins. The display goes dark for a moment, and this page waits for the clock to come back."
          no="Not now"
          yes="Save and restart"
          onYes={save}
          onClose={() => setAsking(false)}
        />
      )}
    </div>
  );
}

// The pins card while the pins are read: the note on top, and a row for
// each job with its pin.
export function HardwareBones({ label = 'Loading pins' }) {
  return (
    <Bones label={label}>
      <Card title="Pins" icon="cable">
        <Bone class="mb-4 h-20 w-full" />
        <div class="grid">
          <BoneSettings n={4} from={1} />
        </div>
      </Card>
    </Bones>
  );
}
