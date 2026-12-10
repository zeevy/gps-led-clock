// Wi-Fi: how the clock is connected, the networks it can see, and the
// network it joins. The saved password never comes to the page.
import { useEffect, useRef, useState } from 'preact/hooks';
import { state } from '../data/clock.js';
import { joinWifi, scanWifi, wifi } from '../data/reads.js';
import { bars, WIFI } from '../data/format.js';
import LIMITS from '../data/limits.json';
import { Button, Card, FactRows, Icon, INPUT, Spinner, StatusHead, Unread } from '../ui/kit.jsx';
import { Bone, BoneFacts, BoneField, BoneHead, Bones } from '../ui/bones.jsx';
import { Field } from '../ui/fields.jsx';
import { WifiSignal } from '../ui/signal.jsx';

// A scan takes a few seconds. The page reads the list once a second until
// it is done, and stops after this many reads.
const SCAN_READS = 30;
const pause = (ms) => new Promise((done) => setTimeout(done, ms));

export function Wifi() {
  const s = state.value;
  const { data, error } = wifi.use();
  const [name, setName] = useState(null);
  const [scanning, setScanning] = useState(false);
  const alive = useRef(true);
  const pass = useRef();
  useEffect(() => () => (alive.current = false), []);

  // Reads the list until the scan is done.
  async function waitScan() {
    setScanning(true);
    for (let i = 0; i < SCAN_READS && alive.current; i++) {
      await pause(1000);
      if (!alive.current) return;
      await wifi.read();
      if (wifi.got.peek().data?.scan !== 'busy') break;
    }
    if (alive.current) setScanning(false);
  }
  async function scan() {
    if (await scanWifi()) waitScan();
  }
  // A scan already running when the screen opens, as one started from
  // another phone, is waited for too.
  useEffect(() => {
    if (data?.scan === 'busy' && !scanning) waitScan();
  }, [data?.scan]);

  if (!data) return error ? <Card><Unread what="Wi-Fi details" again={wifi.read} /></Card> : <WifiBones />;
  const pick = (n) => {
    setName(n);
    pass.current?.focus();
  };
  return (
    <div class="grid grid-cols-1 gap-4">
      <Status s={s} saved={data.ssid} />
      <div class="grid grid-cols-1 gap-4 lg:grid-cols-2">
        <Card
          title="Networks nearby"
          end={
            <Button small kind="secondary" icon="refresh-cw" busy={scanning} onClick={scan}>
              Scan
            </Button>
          }
        >
          <Nets data={data} scanning={scanning} onPick={pick} />
        </Card>
        <Card title="Join a network">
          <JoinForm saved={data.ssid} name={name ?? data.ssid} setName={setName} passRef={pass} />
        </Card>
      </div>
    </div>
  );
}

// The Wi-Fi screen while its details are read: the status card, the
// networks nearby and the form to join one.
export function WifiBones({ label = 'Loading Wi-Fi details' }) {
  return (
    <Bones label={label}>
      <Card title="Wi-Fi" class="@container">
        <div class="grid grid-cols-1 gap-4 @3xl:grid-cols-2 @3xl:items-center @3xl:gap-8">
          <BoneHead />
          <BoneFacts n={3} from={1} />
        </div>
      </Card>
      <div class="grid grid-cols-1 gap-4 lg:grid-cols-2">
        <Card title="Networks nearby" end={<Bone class="h-8 w-24" />}>
          <div class="grid gap-5">
            {[4, 5, 6].map((row) => (
              <div class="flex items-center gap-3">
                <Bone class="size-5" row={row} />
                <Bone class="h-4 w-28" row={row} />
              </div>
            ))}
          </div>
        </Card>
        <Card title="Join a network">
          <div class="grid gap-4">
            <BoneField row={4} />
            <BoneField row={5} />
            <Bone class="h-11 w-full" row={6} />
          </div>
        </Card>
      </div>
    </Bones>
  );
}

// How the clock is connected now. The state, the address and the signal
// come with each state, so they stay current.
function Status({ s, saved }) {
  const online = s.wifi === 'online';
  const link = s.host && `http://${s.host}.local`;
  const state = WIFI[s.wifi] ?? s.wifi;
  return (
    // The saved network and what the Wi-Fi does large, the rest as facts:
    // under it on a phone, beside it on a wider card.
    <Card title="Wi-Fi" class="@container">
      <div class="grid grid-cols-1 gap-4 @3xl:grid-cols-2 @3xl:items-center @3xl:gap-8">
        <StatusHead icon={online ? <WifiSignal rssi={s.rssi} /> : 'wifi'} title={saved || 'No network saved'} sub={saved ? `Saved network, ${state.toLowerCase()}` : state} />
        <FactRows
          rows={[
            ['Address', s.ip || 'None'],
            [
              'Web address',
              link ? (
                <a href={link} class="text-accent-ink underline">
                  {link}
                </a>
              ) : null,
            ],
            ['Signal', online ? `${s.rssi} dBm` : 'None'],
          ]}
        />
      </div>
    </Card>
  );
}

function Nets({ data, scanning, onPick }) {
  if (scanning) {
    return (
      <p class="flex items-center gap-2 text-sm text-muted">
        <Spinner /> Looking for networks...
      </p>
    );
  }
  if (data.scan === 'none') return <p class="text-sm text-muted">Press Scan to look for networks.</p>;
  if (!data.nets?.length) return <p class="text-sm text-muted">No networks found.</p>;
  return (
    <ul class="-mx-2 grid" aria-label="Networks">
      {/* The button's name says it all, as a screen reader does not read
          the pictures inside a button. */}
      {data.nets.map((n) => (
        <li>
          <button
            type="button"
            aria-label={`${n.ssid}, ${n.lock ? 'needs a password' : 'open'}, signal ${bars(n.rssi)} of 4`}
            onClick={() => onPick(n.ssid)}
            class="flex min-h-11 w-full items-center gap-3 rounded-ctl px-2 text-left hover:bg-raised"
          >
            <span class="text-accent-ink">
              <WifiSignal rssi={n.rssi} size={22} />
            </span>
            <span class="min-w-0 flex-1 truncate">{n.ssid}</span>
            {n.lock ? <Icon name="lock" size={16} class="text-muted" /> : <span class="text-xs text-muted">Open</span>}
          </button>
        </li>
      ))}
    </ul>
  );
}

// The network name and its password. The password is sent only when one is
// typed: with the saved name the clock then keeps the saved password, and
// with a new name it joins an open network.
function JoinForm({ saved, name, setName, passRef }) {
  const [pass, setPass] = useState('');
  const [error, setError] = useState('');
  const [busy, setBusy] = useState(false);
  const same = saved && name === saved;
  async function submit(e) {
    e.preventDefault();
    if (!name) return setError('Type the network name.');
    setError('');
    setBusy(true);
    if (await joinWifi(name, pass)) {
      setPass('');
      wifi.read();
    }
    setBusy(false);
  }
  return (
    <form onSubmit={submit} class="grid gap-4">
      <Field label="Network name">
        <input class={INPUT} value={name} onInput={(e) => setName(e.currentTarget.value)} autocomplete="off" autocapitalize="none" autocorrect={false} spellcheck={false} maxLength={LIMITS.wifiNameMax} />
      </Field>
      <Field label="Password">
        <input
          ref={passRef}
          aria-label="Password"
          class={INPUT}
          type="password"
          value={pass}
          placeholder={same ? 'Empty keeps the saved password' : 'Leave empty for an open network'}
          onInput={(e) => setPass(e.currentTarget.value)}
          autocomplete="new-password"
          autocapitalize="none"
          autocorrect={false}
          spellcheck={false}
          maxLength={LIMITS.wifiPasswordMax}
        />
      </Field>
      {error && <p class="text-sm text-bad">{error}</p>}
      <Button type="submit" icon="wifi" busy={busy}>
        Save and join
      </Button>
      <p class="text-sm text-muted">The clock moves to this network at once. This page may lose the clock when it does. Find it again on that network.</p>
    </form>
  );
}
