// Home: the clock's display as it is now, the local time and where it came
// from, the GPS, the next alarm, which opens Alarms, and the Wi-Fi.
import { useLayoutEffect, useState } from 'preact/hooks';
import { sinceState, state } from '../data/clock.js';
import { setTime } from '../data/act.js';
import { alarmText, dateText, localDate, sourceText, timeText, WIFI } from '../data/format.js';
import { Button, Card, Chip, FactRows, Icon } from '../ui/kit.jsx';
import { Bone, BoneFacts, Bones } from '../ui/bones.jsx';
import { Matrix } from '../ui/matrix.jsx';
import { WifiSignal } from '../ui/signal.jsx';

// Draws the part again each second, so the time ticks on between states.
// The timer starts as the part is drawn, not after the next paint.
function useTick() {
  const [, setN] = useState(0);
  useLayoutEffect(() => {
    const t = setInterval(() => setN((n) => n + 1), 1000);
    return () => clearInterval(t);
  }, []);
}

export function Home() {
  const s = state.value;
  return (
    <div class="grid grid-cols-1 gap-4">
      {/* The display over the time on a phone, beside it on a wider card,
          so it is never taller than it needs to be. */}
      <Card class="@container">
        <div class="grid grid-cols-1 gap-4 @3xl:grid-cols-[minmax(0,3fr)_minmax(0,2fr)] @3xl:items-center @3xl:gap-8">
          <Matrix frame={s.frame} bri={s.bri} />
          <Now s={s} />
        </div>
      </Card>
      <div class="grid grid-cols-1 gap-4 md:grid-cols-2">
        <Gps gps={s.gps} />
        <Alarm s={s} />
      </div>
      <WifiLine s={s} />
    </div>
  );
}

// The home screen while the clock's first state is on its way: the display,
// the time, the GPS, the next alarm and the Wi-Fi line.
export function HomeBones({ label }) {
  return (
    <Bones label={label}>
      <Card class="@container">
        <div class="grid grid-cols-1 gap-4 @3xl:grid-cols-[minmax(0,3fr)_minmax(0,2fr)] @3xl:items-center @3xl:gap-8">
          <Bone class="aspect-[7/2] w-full" />
          <div class="grid gap-2">
            <Bone class="h-10 w-44" row={1} />
            <Bone class="h-4 w-48" row={1} />
            <Bone class="h-3.5 w-24" row={2} />
          </div>
        </div>
      </Card>
      <div class="grid grid-cols-1 gap-4 md:grid-cols-2">
        <Card title="GPS">
          <BoneFacts n={3} from={3} />
        </Card>
        <Card title="Next alarm">
          <Bone class="h-8 w-48" row={3} />
        </Card>
      </div>
      <Card>
        <Bone class="h-5 w-56 max-w-full" row={6} />
      </Card>
    </Bones>
  );
}

// The local time and date, ticking, and where the time came from.
function Now({ s }) {
  useTick();
  const since = Math.floor(sinceState());
  const known = s.utc > 0;
  const d = known && localDate(s.utc + since, s.off);
  // Setting the time from this phone is offered only while the clock has no
  // better time: none at all, or only one set from a phone before.
  const fromPhone = s.src === 'none' || s.src === 'phone';
  return (
    <div class="flex flex-wrap items-end justify-between gap-4">
      <div class="grid min-w-0 gap-1">
        <p class="num text-4xl leading-none @3xl:text-5xl" aria-label="Time">
          {known ? timeText(d, s.h24) : '--:--:--'}
        </p>
        <p class="text-sm" aria-label="Date">
          {known ? dateText(d) : 'Date not known yet'}
        </p>
        <p class="flex items-center gap-1 text-sm text-muted" aria-label="Time from">
          <Icon name={s.src === 'gps' ? 'satellite' : s.src === 'ntp' ? 'globe' : s.src === 'phone' ? 'smartphone' : 'clock'} size={16} />
          {sourceText(s.src, s.ago < 0 ? -1 : s.ago + since)}
        </p>
      </div>
      {fromPhone && (
        <Button kind="secondary" icon="smartphone" onClick={setTime}>
          Set from phone
        </Button>
      )}
    </div>
  );
}

function Gps({ gps = {} }) {
  return (
    <Card
      title="GPS"
      end={
        <span class="flex gap-1">
          <Chip tone={gps.data ? 'good' : 'off'}>{gps.data ? 'Sending data' : 'No data'}</Chip>
          <Chip tone={gps.fix ? 'good' : 'off'}>{gps.fix ? 'Fix' : 'No fix'}</Chip>
        </span>
      }
    >
      <FactRows
        rows={[
          ['Satellites seen', gps.seen],
          ['Satellites used', gps.used],
          ['Position fix', gps.fix ? 'Yes' : 'No'],
        ]}
      />
    </Card>
  );
}

const RING = { ringing: ['bad', 'Ringing'], snoozed: ['warn', 'Snoozed'] };

function Alarm({ s }) {
  const today = s.utc > 0 ? localDate(s.utc, s.off) : new Date();
  const ring = RING[s.ring];
  return (
    <Card title="Next alarm" end={ring && <Chip tone={ring[0]} icon="bell">{ring[1]}</Chip>}>
      {/* A tap opens Alarms, to change them. */}
      <a href="#alarms" class="flex items-center gap-2">
        <p class="num flex min-w-0 flex-1 items-center gap-2 text-2xl" aria-label="Next alarm">
          <Icon name="bell" class="text-muted" />
          {alarmText(s.alarm, s.h24, today)}
        </p>
        <span class="flex items-center text-sm text-accent-ink">
          Alarms
          <Icon name="chevron-right" size={18} />
        </span>
      </a>
    </Card>
  );
}

// The Wi-Fi in one line: what it is doing, the signal and the address.
function WifiLine({ s }) {
  const online = s.wifi === 'online';
  return (
    <Card>
      <a href="#wifi" class="flex flex-wrap items-center gap-x-4 gap-y-1" aria-label="Wi-Fi">
        <span class="flex items-center gap-2 font-medium">
          <span class="text-accent-ink">{online ? <WifiSignal rssi={s.rssi} size={22} /> : <Icon name="wifi" size={22} />}</span>
          Wi-Fi: {WIFI[s.wifi] ?? s.wifi}
        </span>
        {online && <span class="num text-sm text-muted">Signal {s.rssi} dBm</span>}
        {s.ip && <span class="num text-sm text-muted">Address {s.ip}</span>}
      </a>
    </Card>
  );
}
