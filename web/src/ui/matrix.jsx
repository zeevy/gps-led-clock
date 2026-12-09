// The clock's 32 by 8 LED display, drawn as round red LEDs on a dark panel.
// It scales to the width it is given and keeps its shape, so a phone and a
// laptop show the same picture.
import LIMITS from '../data/limits.json';

const W = 32;
const H = 8;
const R = 0.36; // an LED's radius, in LED widths
const TOP = LIMITS.brightnessMax;

// A circle as path steps, so all the LEDs of one kind are one path.
const dot = (x, y) => `M${x + 0.5 - R} ${y + 0.5}a${R} ${R} 0 1 0 ${2 * R} 0a${R} ${R} 0 1 0 ${-2 * R} 0`;

// The frame is 64 hex digits: 8 rows from the top, 4 bytes a row, and the
// top bit of a row's first byte is its left LED. Gives the paths of the lit
// and the dark LEDs, and how many are lit.
export function readFrame(frame = '') {
  let lit = '';
  let off = '';
  let count = 0;
  for (let y = 0; y < H; y++) {
    const row = parseInt(frame.slice(y * 8, y * 8 + 8), 16) || 0;
    for (let x = 0; x < W; x++) {
      if ((row >>> (W - 1 - x)) & 1) {
        lit += dot(x, y);
        count++;
      } else {
        off += dot(x, y);
      }
    }
  }
  return { lit, off, count };
}

// `bri` is the display's brightness now, 0 to TOP: a low one draws the lit
// LEDs dimmer, as the room sees them.
export function Matrix({ frame, bri }) {
  const { lit, off, count } = readFrame(frame);
  const level = Math.max(0, Math.min(TOP, bri ?? TOP));
  return (
    <div class="rounded-ctl bg-[#0b0b0d] p-[2.5%] ring-1 ring-black/40">
      <svg viewBox={`0 0 ${W} ${H}`} class="block h-auto w-full" role="img" aria-label={`The clock's display, brightness ${level} of ${TOP}`} data-lit={count}>
        <defs>
          <filter id="glow" x="-10%" y="-50%" width="120%" height="200%">
            <feGaussianBlur stdDeviation="0.25" />
          </filter>
        </defs>
        <path d={off} fill="#ff3b30" opacity="0.08" />
        <g opacity={0.35 + (0.65 * level) / TOP}>
          <path d={lit} fill="#ff3b30" filter="url(#glow)" opacity="0.8" />
          <path d={lit} fill="#ff5a4f" />
        </g>
      </svg>
    </div>
  );
}
