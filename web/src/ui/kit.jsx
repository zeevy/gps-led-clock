// The parts every screen is built from. They take their colours, corners and
// type from the tokens in styles.css, so a look changes no part.
import { useEffect, useLayoutEffect, useRef, useState } from 'preact/hooks';
import { ICONS } from './icons.js';

export function Icon({ name, size = 20, class: cls = '' }) {
  return (
    <svg
      viewBox="0 0 24 24"
      width={size}
      height={size}
      fill="none"
      stroke="currentColor"
      stroke-width="2"
      stroke-linecap="round"
      stroke-linejoin="round"
      aria-hidden="true"
      class={`shrink-0 ${cls}`}
      dangerouslySetInnerHTML={{ __html: ICONS[name] }}
    />
  );
}

export function Spinner({ size = 18 }) {
  return (
    <svg viewBox="0 0 24 24" width={size} height={size} class="shrink-0 animate-spin" aria-hidden="true">
      <circle cx="12" cy="12" r="9" fill="none" stroke="currentColor" stroke-width="3" opacity="0.25" />
      <path d="M21 12a9 9 0 0 0-9-9" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" />
    </svg>
  );
}

const BUTTON = {
  primary: 'bg-accent text-on-accent',
  secondary: 'bg-raised text-ink',
  quiet: 'text-accent-ink',
  danger: 'border border-bad text-bad',
};

// kind: primary, secondary, quiet or danger. busy shows a spinner and stops
// a second tap while the clock answers. small: 36 px, for a card's head.
export function Button({ kind = 'primary', icon, busy, small, children, class: cls = '', ...rest }) {
  return (
    <button
      type="button"
      {...rest}
      disabled={busy || rest.disabled}
      aria-busy={busy || undefined}
      class={`inline-flex ${small ? 'hit relative h-9 px-3 text-sm' : 'h-11 px-4'} items-center justify-center gap-2 rounded-ctl font-medium transition-opacity active:opacity-70 disabled:opacity-40 ${BUTTON[kind]} ${cls}`}
    >
      {busy ? <Spinner /> : icon && <Icon name={icon} size={small ? 16 : 20} />}
      {children}
    </button>
  );
}

// small: 36 px, for the header, where a few sit together.
export function IconButton({ icon, label, kind = 'secondary', small, class: cls = '', ...rest }) {
  return (
    <button
      type="button"
      aria-label={label}
      title={label}
      {...rest}
      class={`grid ${small ? 'hit relative size-9' : 'size-11'} place-items-center rounded-ctl transition-opacity active:opacity-70 disabled:opacity-40 ${BUTTON[kind]} ${cls}`}
    >
      <Icon name={icon} />
    </button>
  );
}

// An on and off setting in a box the size of the controls beside it: its
// words on the left, a round switch on the right, the box tinted while on.
// The whole box toggles. `text` is the words shown when they are not the
// setting's name, such as On or Off in a row that already names it.
// `disabled` greys it out and stops a tap.
export function Switch({ on, onChange, label, text = label, disabled }) {
  return (
    <button
      type="button"
      role="switch"
      aria-checked={on}
      aria-label={label}
      disabled={disabled}
      onClick={() => onChange(!on)}
      class={`flex min-h-11 w-full items-center justify-between gap-2 rounded-ctl px-4 text-left font-medium transition-colors disabled:opacity-40 ${on ? 'bg-accent-soft text-accent-ink' : 'bg-raised'}`}
    >
      <span class="truncate">{text}</span>
      <span class={`relative h-6 w-10 shrink-0 rounded-full transition-colors ${on ? 'bg-accent' : 'bg-muted/85'}`}>
        <span class={`absolute top-1 size-4 rounded-full bg-surface shadow transition-all ${on ? 'left-5' : 'left-1'}`} />
      </span>
    </button>
  );
}

// A control moved in quick steps, such as a slider, sends its value once,
// QUIET_MS after the last step, rather than once a step. later(v) waits to
// send v. now() sends what waits at once. `value` is what waits, null when
// nothing does. What waits when the control goes away is sent then, not
// dropped.
const QUIET_MS = 400;

export function useQuiet(send) {
  const [q] = useState(() => {
    let timer;
    const q = {
      value: null,
      later(v) {
        q.value = v;
        clearTimeout(timer);
        timer = setTimeout(q.now, QUIET_MS);
      },
      now() {
        clearTimeout(timer);
        const v = q.value;
        q.value = null;
        if (v !== null) q.send(v);
      },
    };
    return q;
  });
  q.send = send;
  useEffect(() => q.now, []);
  return q;
}

// onInput follows the finger.
export function Slider({ value, min = 0, max = 100, onInput, label }) {
  return (
    <input
      type="range"
      aria-label={label}
      min={min}
      max={max}
      value={value}
      onInput={(e) => onInput(+e.currentTarget.value)}
      style={{ '--fill': `${Math.min(100, Math.max(0, ((value - min) / (max - min)) * 100))}%` }}
      class="w-full"
    />
  );
}

// One choice of a few, across the whole width it is given, each the same
// size. The highlight under the choice slides to a new one. It is placed by
// measuring the chosen button, and placed again when the row changes size.
export function Segmented({ options, value, onChange, label }) {
  const box = useRef();
  const [thumb, setThumb] = useState(null);
  useLayoutEffect(() => {
    const place = () => {
      const b = box.current?.querySelector('[aria-checked="true"]');
      setThumb(b ? { left: b.offsetLeft, width: b.offsetWidth } : null);
    };
    place();
    const watch = new ResizeObserver(place);
    watch.observe(box.current);
    return () => watch.disconnect();
  }, [value, options.join()]);
  return (
    <div ref={box} role="radiogroup" aria-label={label} class="relative flex w-full gap-1 rounded-ctl bg-raised p-1">
      {thumb && (
        <span
          aria-hidden="true"
          class="absolute inset-y-1 rounded-ctl bg-surface shadow-sm ring-1 ring-thumb-edge transition-[left,width] duration-200 ease-out motion-reduce:transition-none"
          style={{ left: `${thumb.left}px`, width: `${thumb.width}px` }}
        />
      )}
      {options.map((o) => (
        <button
          type="button"
          role="radio"
          aria-checked={o === value}
          onClick={() => onChange(o)}
          class={`hit relative h-9 flex-1 rounded-ctl px-1 text-sm font-medium whitespace-nowrap transition-colors ${o === value ? 'text-ink' : 'text-muted'}`}
        >
          {o}
        </button>
      ))}
    </div>
  );
}

// A drop-down list with its own arrow, 16 px in from the edge as the text
// is. The browser's own sits against the edge.
export function Select({ label, value, onChange, children }) {
  return (
    <div class="relative">
      <select
        aria-label={label}
        value={value}
        onChange={(e) => onChange(e.currentTarget.value)}
        class="h-11 w-full appearance-none rounded-ctl border border-line bg-surface pr-10 pl-4 outline-none focus:border-accent"
      >
        {children}
      </select>
      <Icon name="chevron-down" class="pointer-events-none absolute top-1/2 right-4 -translate-y-1/2 text-muted" />
    </div>
  );
}

// A setting as a row: its name and a note on the left, its control on the
// right, a line under it. On a narrow card the control goes under the name.
// `warn` colours the note. `icon` is an icon's name, drawn on a small tile
// before the name.
export function SettingRow({ icon, title, note, warn, children }) {
  return (
    <div class="@container grid content-center border-b border-line py-3 first:pt-0 last:border-b-0 last:pb-0">
      <div class="grid min-w-0 gap-2 @2xl:grid-cols-[1fr_24rem] @2xl:items-center @2xl:gap-4">
        <div class="flex min-w-0 items-center gap-3">
          {icon && (
            <div class="grid size-9 shrink-0 place-items-center rounded-ctl bg-accent-soft text-accent-ink">
              <Icon name={icon} size={18} />
            </div>
          )}
          <div class="grid min-w-0">
            <span class="font-medium">{title}</span>
            {note && <span class={`text-xs ${warn ? 'text-warn' : 'text-muted'}`}>{note}</span>}
          </div>
        </div>
        <div class="grid">{children}</div>
      </div>
    </div>
  );
}

// A text box's look, for the inputs each form has.
export const INPUT = 'h-11 w-full min-w-0 rounded-ctl border border-line bg-surface px-4 outline-none focus:border-accent';

// Facts as rows, the name on the left and the value on the right, a line
// under each. A row is [name, value]. A value not known is ---.
export function FactRows({ rows }) {
  return (
    <dl class="grid grid-cols-1 [&>:last-child]:border-b-0">
      {rows.map(([name, value]) => (
        <div class="flex items-center justify-between gap-2 border-b border-line py-2">
          <dt class="shrink-0 text-sm whitespace-nowrap text-muted">{name}</dt>
          <dd class="num truncate text-sm" title={typeof value === 'string' ? value : undefined}>
            {value ?? '---'}
          </dd>
        </div>
      ))}
    </dl>
  );
}

// A bar 8 px tall, filled to `pct` per cent. `label` names it for a screen
// reader.
export function Bar({ pct, label }) {
  return (
    <div class="flex h-2 overflow-hidden rounded-ctl bg-raised" role="progressbar" aria-label={label} aria-valuenow={Math.round(pct)}>
      <div class="rounded-ctl bg-accent" style={{ width: `${pct}%` }} />
    </div>
  );
}

// A grey box that pulses where something is still being read.
export function Loading({ class: cls = 'h-14' }) {
  return <div class={`animate-pulse rounded-ctl bg-raised ${cls}`} aria-hidden="true" />;
}

// In place of something the clock did not give when asked.
export function Unread({ what, again }) {
  return (
    <div class="grid justify-items-start gap-4">
      <p class="text-muted">The {what} could not be read.</p>
      <Button kind="secondary" icon="refresh-cw" onClick={again}>
        Try again
      </Button>
    </div>
  );
}

const TONE = {
  accent: 'bg-accent/15 text-accent-ink',
  good: 'bg-good/15 text-good',
  warn: 'bg-warn/15 text-warn',
  bad: 'bg-bad/15 text-bad',
  off: 'bg-raised text-muted',
};

// A short state, such as Fix or Ringing.
export function Chip({ tone = 'accent', icon, children }) {
  return (
    <span class={`inline-flex h-6 items-center gap-1 rounded-ctl px-2 text-xs font-semibold whitespace-nowrap ${TONE[tone]}`}>
      {icon && <Icon name={icon} size={14} />}
      {children}
    </span>
  );
}

// A card, with an optional small title, an icon before it and a part at the
// title's end.
export function Card({ title, icon, end, children, class: cls = '' }) {
  return (
    <section class={`rounded-card border border-edge bg-surface p-4 shadow-card ${cls}`}>
      {title && (
        <header class="mb-4 flex min-h-6 items-center justify-between gap-2">
          <h2 class="label flex items-center gap-2">
            {icon && <Icon name={icon} size={16} class="text-accent-ink" />}
            {title}
          </h2>
          {end}
        </header>
      )}
      {children}
    </section>
  );
}

// The head of a status card: a large icon tile, a large line and a small
// one. `icon` is an icon's name, or a drawing of its own for the tile, such
// as the Wi-Fi signal's bars.
export function StatusHead({ icon, title, sub }) {
  return (
    <div class="flex items-center gap-4">
      <div class="grid size-14 shrink-0 place-items-center rounded-card bg-accent-soft text-accent-ink">
        {typeof icon === 'string' ? <Icon name={icon} size={28} /> : icon}
      </div>
      <div class="min-w-0 flex-1">
        <p class="line-clamp-2 text-2xl font-semibold wrap-anywhere">{title}</p>
        {sub && <p class="truncate text-sm text-muted">{sub}</p>}
      </div>
    </div>
  );
}

// A question before an action that cannot be taken back: what happens, and
// two buttons, the safe one first.
export function Ask({ title, text, no, yes, kind = 'primary', onYes, onClose }) {
  const go = () => {
    onClose();
    onYes();
  };
  return (
    <Modal title={title} cancel={no} onClose={onClose} actions={<Button kind={kind} onClick={go}>{yes}</Button>}>
      <p class="text-sm">{text}</p>
    </Modal>
  );
}

// Every dialog: a title, the content, and a row of buttons at the foot that
// stays in view when the dialog scrolls. On the right a quiet `cancel`, then
// `actions`, the main button last. With no `actions` the content has its own
// button, as a form: a Close key by the title takes Cancel's place.
// `onSubmit` makes the dialog a form.
export function Modal({ title, onClose, onSubmit, cancel = 'Cancel', actions, children }) {
  const Body = onSubmit ? 'form' : 'div';
  return (
    <Dialog onClose={onClose} class="m-auto w-[min(32rem,calc(100%-2rem))] max-w-none rounded-card">
      <Body onSubmit={onSubmit} class="grid grid-cols-1 gap-4 p-4">
        <div class={`flex items-center justify-between gap-2 ${actions ? '' : '-my-2'}`}>
          <h2 class="min-w-0 text-lg font-semibold wrap-anywhere">{title}</h2>
          {!actions && <IconButton icon="x" label="Close" kind="quiet" onClick={onClose} />}
        </div>
        {children}
        {actions && (
          <div class="sticky bottom-0 -mb-4 flex flex-wrap items-center justify-end gap-2 bg-surface pb-4">
            <Button kind="quiet" onClick={onClose}>
              {cancel}
            </Button>
            {actions}
          </div>
        )}
      </Body>
    </Dialog>
  );
}

// A short note that the last action worked or did not.
export function Toast({ tone = 'good', children }) {
  return (
    <div role="status" class="flex items-center gap-2 rounded-ctl border border-line bg-surface px-4 py-2 shadow-lg motion-safe:animate-rise">
      <Icon name={tone === 'good' ? 'circle-check' : 'triangle-alert'} class={tone === 'good' ? 'text-good' : 'text-bad'} />
      <span class="flex-1 text-sm">{children}</span>
    </div>
  );
}

// A line across a card or a screen when something needs attention.
export function Banner({ tone = 'warn', icon = 'triangle-alert', children, action }) {
  return (
    <div class={`flex flex-wrap items-center gap-2 rounded-ctl px-4 py-2 text-sm leading-5 ${tone === 'off' ? 'border border-line bg-surface text-muted' : TONE[tone]}`}>
      <Icon name={icon} />
      <span class="min-w-0 flex-1">{children}</span>
      {action}
    </div>
  );
}

// A native modal dialog, open while it is drawn: Escape and a tap outside
// close it.
export function Dialog({ onClose, class: cls = '', children }) {
  const ref = useRef();
  useEffect(() => ref.current.showModal(), []);
  return (
    <dialog
      ref={ref}
      onClose={onClose}
      onClick={(e) => e.target === ref.current && onClose()}
      class={`bg-surface text-ink shadow-xl backdrop:bg-black/50 motion-safe:animate-rise ${cls}`}
    >
      {children}
    </dialog>
  );
}
