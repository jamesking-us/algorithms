// Keeps the editor in sight while a phone's keyboard is open.
//
// The keyboard covers the lower half of the page without the page knowing. The browser scrolls to
// what is typed only once a letter is typed, so until then the code can be behind the keyboard; and
// when it does scroll it can take the bar with Run on it off the top.

interface Span {
  top: number;
  bottom: number;
}

/** Pixels kept free above the bar: a phone's clock and camera can lie over the top of the page. */
const ABOVE = 64;
/** Pixels kept free under the line being typed: a phone floats its own buttons and the site's address there. */
const BELOW = 112;

/**
 * How far to scroll the page down for the bar and the line being typed to be seen, with `seen` the part of
 * the page above the keyboard; 0 when they are. The bar goes to the top, where most of the code
 * shows under it. When there is not room for both, as on a phone held sideways, the line comes first.
 */
export function pageShift(bar: Span, line: Span, seen: Span): number {
  const height = seen.bottom - seen.top;
  const top = seen.top + Math.min(ABOVE, height * 0.15);
  const bottom = seen.bottom - Math.min(BELOW, height * 0.3);
  if (bar.top >= top && line.bottom <= bottom) return 0;
  // Never so far that the line itself goes off the top.
  return Math.min(Math.max(bar.top - top, line.bottom - bottom), Math.max(line.top - top, line.bottom - bottom));
}

/** Pixels that something as tall as a keyboard covers at least; a browser's own bars coming and going are less. */
const KEYBOARD = 120;
/** When to look, in milliseconds after the keyboard starts to open or a line is chosen: it slides in, and the browser may scroll too. */
const LOOKS = [120, 350, 700, 1100];

/** Scroll the page as `pageShift` says whenever the keyboard opens for `element`, or another line in it is chosen. */
export function keepAboveKeyboard(element: HTMLElement, bar: HTMLElement, line: () => Span): void {
  const seen = window.visualViewport;
  if (!seen || !window.matchMedia('(pointer: coarse)').matches) return;
  let [width, full, open] = [seen.width, 0, false];
  let timers: number[] = [];

  /** Whether the keyboard is open: it takes a good part of the most that has been seen at this width. */
  const look = (): boolean => {
    if (Math.abs(seen.width - width) > 1) [width, full] = [seen.width, 0];
    full = Math.max(full, seen.height, document.documentElement.clientHeight);
    return seen.height < full - KEYBOARD;
  };
  const cancel = () => {
    timers.forEach((timer) => window.clearTimeout(timer));
    timers = [];
  };
  const reveal = () => {
    // A page the reader has zoomed into is theirs to move.
    if (!look() || seen.scale > 1.01 || !element.contains(document.activeElement)) return;
    const by = pageShift(bar.getBoundingClientRect(), line(), { top: seen.offsetTop, bottom: seen.offsetTop + seen.height });
    if (Math.abs(by) > 1) window.scrollBy({ top: by, behavior: 'instant' });
  };
  const watch = () => {
    cancel();
    timers = LOOKS.map((wait) => window.setTimeout(reveal, wait));
  };

  look();
  seen.addEventListener('resize', () => {
    const [was, turned] = [open, Math.abs(seen.width - width) > 1];
    open = look();
    // Not at every change of size: with the keyboard open, the browser's bars still come and go as the reader scrolls.
    if (open && (!was || turned)) watch();
  });
  element.addEventListener('focusin', watch);
  element.addEventListener('click', (event) => {
    if (!(event.target instanceof Element && event.target.closest('button, summary'))) watch();
  });
  // A reader who scrolls has taken over.
  window.addEventListener('touchmove', cancel, { passive: true });
}
