// The Wi-Fi signal as the Wi-Fi symbol with a dot and three arcs. The dot is
// always lit, and one more arc above -80, -70 and -60 dBm. The arcs not
// reached stay faint.
import { bars } from '../data/format.js';

const arc = (r) => {
  const d = r * Math.SQRT1_2;
  return `M${12 - d} ${20 - d}A${r} ${r} 0 0 1 ${12 + d} ${20 - d}`;
};

export function WifiSignal({ rssi, size = 32 }) {
  const lit = bars(rssi) - 1;
  return (
    <svg viewBox="0 0 24 24" width={size} height={size} fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" role="img" aria-label={`Signal ${lit + 1} of 4 bars, ${rssi} dBm`}>
      <path d="M12 20h.01" stroke-width="3" />
      {[0, 1, 2].map((i) => (
        <path d={arc(5 + i * 5)} opacity={i < lit ? 1 : 0.3} />
      ))}
    </svg>
  );
}
