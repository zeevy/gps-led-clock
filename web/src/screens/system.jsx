// System: the firmware and the board, signing in, a new PIN, and a restart.
import { useEffect, useState } from 'preact/hooks';
import { pinAsked, signedIn, state } from '../data/clock.js';
import { act, say } from '../data/act.js';
import { BOARDS, duration, kb } from '../data/format.js';
import { Ask, Button, Card, Chip, FactRows, INPUT, Modal, SettingRow, StatusHead } from '../ui/kit.jsx';

export function System() {
  const s = state.value;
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
  const restart = async () => {
    if (await act('/api/reboot', {}, true)) setAway(s.up);
  };
  return (
    <div class="grid grid-cols-1 gap-4">
      <Card title="Firmware">
        <StatusHead icon="cpu" title={`Version ${s.ver}`} sub={BOARDS[s.board] ?? s.board} />
        {away !== null && <p class="mt-4 text-sm font-semibold text-accent-ink">Restarting. This page waits for the clock.</p>}
        <div class="mt-4">
          <FactRows
            rows={[
              ['Board', s.board],
              ['Up for', duration(s.up)],
              ['Free memory', kb(s.heap)],
            ]}
          />
        </div>
      </Card>
      <Card title="Access">
        <SettingRow title="Sign in" note={signedIn.value ? 'This browser can change the clock.' : 'Changes need the 6 digit PIN.'}>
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
        <SettingRow title="PIN" note="A new PIN signs every browser out.">
          <Button kind="secondary" onClick={() => setPinForm(true)}>
            Change PIN
          </Button>
        </SettingRow>
        <SettingRow title="Restart" note="The clock starts again in about a second.">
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
