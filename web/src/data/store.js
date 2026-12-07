// What this browser keeps for the page.

// A value this browser keeps, or null, and keeping one. In a private window,
// or with site data blocked, nothing is kept and the page goes on without it.
export function load(key) {
  try {
    return localStorage.getItem(key);
  } catch {
    return null;
  }
}
export function keep(key, value) {
  try {
    localStorage.setItem(key, value);
  } catch {
    // Not kept: the choice lasts until the page closes.
  }
}
