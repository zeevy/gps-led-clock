// Form parts that more than one screen uses: the days of the week as chips,
// and a text box for what the clock scrolls.
import { DAYS, dayBit, WELCOME_MAX, welcomeText } from '../data/format.js';
import { INPUT } from './kit.jsx';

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
