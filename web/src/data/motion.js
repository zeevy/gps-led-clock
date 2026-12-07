// A change of screen made as one view transition: the browser fades from the
// old view to the new one. A browser without view transitions, or a device
// that asks for less motion, gets the change at once.
const less = matchMedia('(prefers-reduced-motion: reduce)');

export function withMotion(change) {
  if (!document.startViewTransition || less.matches) return change();
  // The page draws the change on the next turn, after it is made. The
  // transition waits for that before it takes its picture of the new view.
  document.startViewTransition(() => {
    change();
    return new Promise((done) => setTimeout(done));
  });
}
