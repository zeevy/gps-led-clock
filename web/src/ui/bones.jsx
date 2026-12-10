// Grey shapes in place of what a screen shows, until the clock answers.
// Each is shaped like the screen it stands for, so nothing jumps when the
// answer comes. Each row breathes a little after the row above it.
import { Card } from './kit.jsx';

// One grey shape. `row` is its row in the card, which sets when it breathes.
export function Bone({ class: cls = '', row = 0 }) {
  return <div class={`breathe rounded-ctl bg-bone ${cls}`} style={row ? { animationDelay: `${row * 160}ms` } : undefined} aria-hidden="true" />;
}

// The shapes of one screen, marked busy. `label` is what a screen reader
// says in their place.
export function Bones({ label, class: cls = 'grid grid-cols-1 gap-4', children }) {
  return (
    <div class={cls} aria-busy="true">
      <p class="sr-only">{label}</p>
      {children}
    </div>
  );
}

// The head of a status card: the large icon tile, a large line and a small
// one under it.
export function BoneHead() {
  return (
    <div class="flex items-center gap-4">
      <Bone class="size-14 shrink-0 rounded-card" />
      <div class="grid flex-1 gap-2">
        <Bone class="h-7 w-32" />
        <Bone class="h-3.5 w-44 max-w-full" />
      </div>
    </div>
  );
}

// `n` facts, a name at the left and a value at the right.
export function BoneFacts({ n, from = 0 }) {
  return (
    <div class="grid grid-cols-1">
      {Array.from({ length: n }, (_, i) => (
        <div class="flex items-center justify-between gap-2 border-b border-line py-2.5 last:border-b-0">
          <Bone class="h-3.5 w-24" row={from + i} />
          <Bone class="h-3.5 w-20" row={from + i} />
        </div>
      ))}
    </div>
  );
}

// `n` setting rows: an icon tile, a name and a note, and the control under
// them, or beside them in a wide card.
export function BoneSettings({ n, from = 0 }) {
  return Array.from({ length: n }, (_, i) => (
    <div class="@container border-b border-line py-3 first:pt-0 last:border-b-0 last:pb-0">
      <div class="grid gap-2 @2xl:grid-cols-[1fr_24rem] @2xl:items-center @2xl:gap-4">
        <div class="flex items-center gap-3">
          <Bone class="size-9 shrink-0" row={from + i} />
          <div class="grid flex-1 gap-1.5">
            <Bone class="h-4 w-28" row={from + i} />
            <Bone class="h-3 w-40 max-w-full" row={from + i} />
          </div>
        </div>
        <Bone class="h-11 w-full" row={from + i} />
      </div>
    </div>
  ));
}

// A box to type in, with its name over it.
export function BoneField({ row = 0 }) {
  return (
    <div class="grid gap-2">
      <Bone class="h-3.5 w-28" row={row} />
      <Bone class="h-11 w-full" row={row} />
    </div>
  );
}

// A list card: its title, its add button, `n` rows with a line and a
// smaller one under it, and the count under the list. `first` and `end` are
// the sizes of a row's first line and of the shape at its right.
export function BoneList({ title, label, n, first, end }) {
  return (
    <Bones label={label}>
      <Card title={title} end={<Bone class="h-9 w-32" />}>
        <div class="grid">
          {Array.from({ length: n }, (_, i) => (
            <div class="flex min-h-14 items-center gap-3 border-b border-line py-3 first:pt-0 last:border-b-0 last:pb-0">
              <div class="grid flex-1 gap-2">
                <Bone class={first} row={i} />
                <Bone class="h-3.5 w-32" row={i} />
              </div>
              <Bone class={`shrink-0 ${end}`} row={i} />
            </div>
          ))}
        </div>
        <Bone class="mt-4 h-3.5 w-24" row={n} />
      </Card>
    </Bones>
  );
}
