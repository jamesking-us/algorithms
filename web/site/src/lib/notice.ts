// Small messages that go away by themselves, one at a time: a topic passed, a badge earned, a level reached.
// They stand over the top of the animation's picture, away from its controls, and let every click through.

const SHOWN = 4000;
const BETWEEN = 300;

const waiting: string[] = [];
let region: HTMLElement | null = null;
let busy = false;

/** The region messages are said in. A screen reader says what changes in it, so it is there before the first one. */
export function prepareNotices(): void {
  if (region) return;
  region = document.createElement('div');
  region.className = 'notice';
  region.setAttribute('role', 'status');
  document.body.append(region);
}

export function notice(text: string): void {
  waiting.push(text);
  if (!busy) void run();
}

const rest = (ms: number) => new Promise<void>((done) => setTimeout(done, ms));

async function run(): Promise<void> {
  busy = true;
  prepareNotices();
  const shown = region!;
  window.addEventListener('scroll', place, { passive: true });
  window.addEventListener('resize', place);
  while (waiting.length > 0) {
    // In full screen only what is inside the element that fills it can be seen.
    const home = document.fullscreenElement ?? document.body;
    if (shown.parentElement !== home) {
      home.append(shown);
      await rest(100);
    }
    place();
    const words = document.createElement('span');
    words.textContent = waiting.shift()!;
    shown.replaceChildren(words);
    await rest(SHOWN);
    shown.replaceChildren();
    await rest(BETWEEN);
  }
  window.removeEventListener('scroll', place);
  window.removeEventListener('resize', place);
  busy = false;
}

/** Over the top of the picture while it is on screen, and otherwise at the top of the window. */
function place(): void {
  const stage = document.querySelector('algo-player .ap-stage')?.getBoundingClientRect();
  const seen = stage !== undefined && stage.bottom > 90 && stage.top < innerHeight - 90;
  region!.style.top = `${seen ? Math.max(10, stage.top + 10) : 10}px`;
  region!.style.left = `${seen ? stage.left + stage.width / 2 : document.documentElement.clientWidth / 2}px`;
}
