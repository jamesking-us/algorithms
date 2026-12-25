// Keeps the editor in sight while a phone's keyboard is open.
//
// The keyboard covers the lower half of the page without the page knowing. The browser scrolls to
// what is typed only once a letter is typed, so until then the code can be behind the keyboard; and
// when it does scroll it can take the bar with Run on it off the top.

interface Span {
  top: number;
  bottom: number;
}

/** Pixels kept free above the bar and under the line being typed. What a phone lays over the page, its clock and floating buttons, is already left out of what `visualViewport` calls seen. */
const [ABOVE, BELOW] = [16, 16];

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

/** How long to go on looking after the keyboard may have changed, and how often: it slides in, and the browser may scroll too. */
const [WATCH, EVERY] = [3000, 150];
/** The most times to move the page for one change. More would be a tug of war with the browser. */
const MOVES = 4;
/** Pixels a finger moves before it is scrolling rather than tapping. */
const SLOP = 10;

/**
 * Scroll the page as `pageShift` says whenever the keyboard opens for `element`, or another line in it is
 * chosen. `line` brings the line being typed into view inside the editor and says where it is.
 */
export function keepAboveKeyboard(element: HTMLElement, bar: HTMLElement, line: () => Span): void {
  const seen = window.visualViewport;
  if (!seen || !window.matchMedia('(pointer: coarse)').matches) return;
  const page = document.documentElement;
  let [width, height] = [seen.width, seen.height];
  /** The page's own size, at its tallest for this width: most browsers lay a keyboard over it, some make it shorter. */
  let [across, full] = [page.clientWidth, page.clientHeight];
  let [timer, since, moves, last] = [0, 0, 0, ''];
  /** Whether the reader has scrolled since choosing a line: the page is then theirs to move. */
  let taken = false;
  let finger: { x: number; y: number } | null = null;

  /** The part of the page seen above the keyboard, as `getBoundingClientRect` counts; null when no keyboard is open or it is still changing. */
  const above = (): Span | null => {
    if (page.clientWidth !== across) [across, full] = [page.clientWidth, 0];
    full = Math.max(full, page.clientHeight);
    // Not `offsetTop`: Safari counts rectangles from what is seen, and other browsers from the page behind it.
    const top = seen.pageTop - window.scrollY;
    const now = [seen.width, seen.height, seen.pageTop, window.scrollY].map(Math.round).join();
    const settled = now === last;
    last = now;
    // While a phone is turned, the page has its new size for half a second before the rest does. Nearly the same
    // is the same: something wider than the screen can stretch what the browser says is seen a little.
    if (!settled || Math.abs(seen.width * seen.scale - across) > across * 0.15) return null;
    // A browser's own bars coming and going cover less than this.
    return seen.height < full - Math.min(100, full * 0.25) ? { top, bottom: top + seen.height } : null;
  };
  const stop = () => window.clearInterval(timer);
  const look = () => {
    if (taken || moves >= MOVES || performance.now() - since > WATCH || !element.contains(document.activeElement)) return stop();
    const free = above();
    // A page the reader has zoomed into is theirs too.
    if (!free || seen.scale > 1.01) return;
    const at = line();
    const by = pageShift(bar.getBoundingClientRect(), at, free);
    if (Math.abs(by) <= 2) return;
    moves += 1;
    window.scrollBy({ top: by, behavior: 'instant' });
  };
  const watch = () => {
    stop();
    [since, moves, last] = [performance.now(), 0, ''];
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
  // What the browser says is out of date until it gives the new width.
  window.addEventListener('orientationchange', stop);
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
