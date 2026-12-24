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
const KEYBOARD = 100;
/** The part of a phone's page left above its keyboard, at least, for a browser that does not say. */
const LEFT = 0.55;
/** Milliseconds to wait for the browser to say how much the keyboard covers, before going by `LEFT`. */
const PATIENCE = 600;
/** How long to go on looking after the keyboard may have changed, and how often: it slides in, slower on some phones, and the browser may scroll too. */
const [WATCH, EVERY] = [3000, 150];
/** Pixels a finger moves before it is scrolling rather than tapping. */
const SLOP = 10;

/**
 * Scroll the page as `pageShift` says whenever the keyboard opens for `element`, or another line in it is
 * chosen. `line` brings the line being typed into view inside the editor and says where it is.
 */
export function keepAboveKeyboard(element: HTMLElement, bar: HTMLElement, line: () => Span): void {
  const seen = window.visualViewport;
  if (!seen || !window.matchMedia('(pointer: coarse)').matches) return;
  const phone = Math.min(window.screen.width, window.screen.height) < 500;
  const page = document.documentElement;
  let [width, height] = [seen.width, seen.height];
  /** The page's own size, at its tallest for this width: most browsers lay a keyboard over it, some make it shorter. */
  let [across, full] = [page.clientWidth, page.clientHeight];
  let [timer, since] = [0, 0];
  /** Whether the reader has scrolled since choosing a line: the page is then theirs to move. */
  let taken = false;
  let finger: { x: number; y: number } | null = null;

  /** Where the part of the page above the keyboard ends, or null when no keyboard is known to be open. */
  const edge = (): number | null => {
    if (page.clientWidth !== across) [across, full] = [page.clientWidth, 0];
    full = Math.max(full, page.clientHeight);
    if (seen.height < full - KEYBOARD) return seen.offsetTop + seen.height;
    return phone && performance.now() - since > PATIENCE ? seen.offsetTop + full * LEFT : null;
  };
  const stop = () => window.clearInterval(timer);
  const look = () => {
    if (taken || performance.now() - since > WATCH || !element.contains(document.activeElement)) return stop();
    const bottom = edge();
    // A page the reader has zoomed into is theirs too.
    if (bottom === null || seen.scale > 1.01) return;
    const at = line();
    const by = pageShift(bar.getBoundingClientRect(), at, { top: seen.offsetTop, bottom });
    if (Math.abs(by) > 1) window.scrollBy({ top: by, behavior: 'instant' });
  };
  const watch = () => {
    stop();
    since = performance.now();
    timer = window.setInterval(look, EVERY);
  };
  const chosen = () => {
    taken = false;
    watch();
  };

  seen.addEventListener('resize', () => {
    const turned = Math.abs(seen.width - width) > 1;
    const less = seen.height < height - 1;
    [width, height] = [seen.width, seen.height];
    if (turned) taken = false;
    if ((turned || less) && !taken && element.contains(document.activeElement)) watch();
  });
  element.addEventListener('focusin', chosen);
  element.addEventListener('click', (event) => {
    if (!(event.target instanceof Element && event.target.closest('button, summary'))) chosen();
  });
  const touch = (event: TouchEvent) => {
    const at = event.touches[0];
    if (!at) return;
    if (event.type === 'touchstart' || !finger) finger = { x: at.clientX, y: at.clientY };
    else if (Math.hypot(at.clientX - finger.x, at.clientY - finger.y) > SLOP) taken = true;
  };
  window.addEventListener('touchstart', touch, { passive: true });
  window.addEventListener('touchmove', touch, { passive: true });
}

/**
 * Keep `bar` where it is on the screen while what is above it on the page changes height. Some browsers
 * see to that themselves and Safari does not, so this only makes up what is missing. Returns what to call
 * once the change is made. A bar off the top is brought back, to where it can be read.
 */
export function holdInPlace(bar: HTMLElement): () => void {
  const before = bar.getBoundingClientRect();
  if (before.bottom < 0 || before.top > window.innerHeight) return () => undefined;
  const top = Math.max(before.top, window.matchMedia('(pointer: coarse)').matches ? Math.min(ABOVE, window.innerHeight * 0.15) : 0);
  return () => {
    let [mine, looks] = [true, 0];
    const leave = () => (mine = false);
    window.addEventListener('pointerdown', leave, { passive: true, once: true });
    window.addEventListener('wheel', leave, { passive: true, once: true });
    window.addEventListener('keydown', leave, { once: true });
    // Two frames for a browser that sees to it itself; later looks for a keyboard on its way out.
    const look = () => {
      if (!mine || !bar.isConnected) return;
      const by = bar.getBoundingClientRect().top - top;
      if (Math.abs(by) > 1) window.scrollBy({ top: by, behavior: 'instant' });
      if (++looks < 6) window.setTimeout(look, 120);
    };
    requestAnimationFrame(() => requestAnimationFrame(look));
  };
}
