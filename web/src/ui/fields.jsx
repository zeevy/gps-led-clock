// Form parts that more than one screen uses: a control with its name over
// it, a box for the PIN, the days of the week as chips, a text box for what
// the clock scrolls, and a way to fill a box again from a new value.
import { useEffect, useRef } from 'preact/hooks';
import { DAYS, dayBit, WELCOME_MAX, welcomeText } from '../data/format.js';
import LIMITS from '../data/limits.json';
import { INPUT } from './kit.jsx';

// A control with its name over it. It is a label, so a tap on the name goes
// to the box. `group` is for a row of buttons, such as the day chips: a tap
// on the name must not press the first button, so it is not a label there.
export function Field({ label, group, class: cls = '', children }) {
  const Tag = group ? 'div' : 'label';
  return (
    <Tag class={`grid min-w-0 gap-1 ${cls}`}>
      <span class="label">{label}</span>
      {children}
    </Tag>
  );
}

// A box for the PIN: digits only, as many as the clock's PIN has, and the
// phone's number pad. `isNew` is for a PIN being set, so a password manager
// offers to save it rather than fill the old one in. `big` is the large box
// of the sign in dialog.
export function PinInput({ label, value, onChange, isNew, big }) {
  return (
    <input
      type="password"
      aria-label={label}
      inputmode="numeric"
      autocomplete={isNew ? 'new-password' : 'current-password'}
      maxLength={LIMITS.pinDigits}
      value={value}
      onInput={(e) => {
        // The box shows what is kept at once, even when a key that is not a
        // digit is dropped, which would leave the PIN as it was.
        const digits = e.currentTarget.value.replace(/\D/g, '').slice(0, LIMITS.pinDigits);
        e.currentTarget.value = digits;
        onChange(digits);
      }}
      class={big ? 'num h-14 w-full min-w-0 rounded-ctl border border-line bg-bg text-center text-2xl tracking-[0.5em] outline-none focus:border-accent' : `${INPUT} num`}
    />
  );
}

// The days of the week, Monday first, each a chip that is on or off.
// `value` is the clock's day bits.
export function DayPick({ value, onChange, label = 'Days' }) {
  return (
    <div role="group" aria-label={label} class="grid grid-cols-7 gap-1">
      {DAYS.map((d, i) => {
        const on = !!(value & dayBit(i));
        return (
          <button
            type="button"
            aria-pressed={on}
            onClick={() => onChange(value ^ dayBit(i))}
            class={`h-11 rounded-ctl text-sm font-medium transition-colors ${on ? 'bg-accent text-on-accent' : 'bg-raised text-muted'}`}
          >
            {d}
          </button>
        );
      })}
    </div>
  );
}

// A text the clock scrolls, kept to what it can show as it is typed, as the
// welcome text is, with the characters used under it.
export function ScrollText({ label, value, onChange, placeholder }) {
  return (
    <div class="grid gap-1">
      <input
        aria-label={label}
        class={INPUT}
        value={value}
        maxLength={WELCOME_MAX}
        placeholder={placeholder}
        autocomplete="off"
        onInput={(e) => {
          // The box shows what is kept at once, even when the filter drops
          // the last key, which would leave the text as it was.
          const kept = welcomeText(e.currentTarget.value);
          e.currentTarget.value = kept;
          onChange(kept);
        }}
      />
      <span class="num text-right text-xs text-muted" aria-label="Characters used">
        {value.length} / {WELCOME_MAX}
      </span>
    </div>
  );
}

// Runs `take` when `value` changes after the first draw, not at the first
// draw. A box filled from the value is right then already, and an effect
// at the first draw runs a frame late, so it would wipe text typed at once.
export function useChanged(value, take) {
  const last = useRef(value);
  useEffect(() => {
    if (last.current === value) return;
    last.current = value;
    take();
  }, [value]);
}
