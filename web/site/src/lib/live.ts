// Live lectures: the lecture page passes the step on its screen to a room, and the join page
// follows it. The room is a small service of its own (see /live in the repository); this is the
// part both pages share: where the service is, what may be said to it, and a connection that
// comes back by itself when a phone's network drops.
//
// Nothing here trusts the other end. What a follower is sent names a topic, an input, a step and a
// language; each is checked to be exactly that before the page acts on it.

/** Where the service is looked for. The pages offer live lectures only when it answers. */
export const LIVE_SERVICE = 'https://live.visualalgorithms.org';
/** For work on this machine: a service on the local machine, named in the browser's storage. */
export const LIVE_OVERRIDE = 'algoviz.live';
const LOCAL = /^http:\/\/(127\.0\.0\.1|localhost):\d{2,5}$/;

export function service(): string {
  try {
    const local = localStorage.getItem(LIVE_OVERRIDE);
    if (local && LOCAL.test(local)) return local;
  } catch { /* no storage: the real one */ }
  return LIVE_SERVICE;
}

/** Whether the service is there. Asked once for a page. */
let asked: Promise<boolean> | null = null;
export function available(): Promise<boolean> {
  asked ??= fetch(`${service()}/health`, { signal: AbortSignal.timeout(4000), cache: 'no-store' })
    .then(async (response) => response.ok && (await response.text()) === 'ok', () => false);
  return asked;
}

// Letters and digits that are not mistaken for one another when read off a projector.
const ALPHABET = 'ABCDEFGHJKLMNPQRSTUVWXYZ23456789';
export const CODE = /^[A-HJ-NP-Z2-9]{6}$/;

export function newCode(): string {
  return Array.from(crypto.getRandomValues(new Uint8Array(6)), (byte) => ALPHABET[byte % ALPHABET.length]).join('');
}

/** The secret that makes a page the lecturer of its room. */
export function newKey(): string {
  return Array.from(crypto.getRandomValues(new Uint8Array(16)), (byte) => byte.toString(16).padStart(2, '0')).join('');
}

/** A code as someone typed it: any case, with or without the space in the middle. Null if it is not one. */
export function readCode(typed: string): string | null {
  const code = typed.toUpperCase().replace(/[^A-Z0-9]/g, '');
  return CODE.test(code) ? code : null;
}

/** A code as it is shown: in two halves. */
export const showCode = (code: string): string => `${code.slice(0, 3)} ${code.slice(3)}`;

export const LIVE_LANGS = ['python', 'cpp', 'csharp', 'java', 'typescript', 'go', 'rust', 'c'] as const;
export interface LiveState { topic: string; input: string; step: number; lang: (typeof LIVE_LANGS)[number] }
export interface LivePoll { step: number; choices: string[] }
export interface LiveReveal { step: number; answer: number; counts: number[]; n: number }

const TOPIC = /^[a-z0-9-]{1,40}\/[a-z0-9-]{1,80}$/;
const INPUT = /^[A-Za-z0-9_-]{0,80}$/;
const step = (value: unknown): value is number => Number.isInteger(value) && (value as number) >= 0 && (value as number) <= 1_000_000;

export function cleanState(message: Record<string, unknown>): LiveState | null {
  const { topic, input = '', lang = 'python' } = message;
  if (typeof topic !== 'string' || !TOPIC.test(topic)) return null;
  if (typeof input !== 'string' || !INPUT.test(input)) return null;
  if (!step(message.step)) return null;
  if (!LIVE_LANGS.includes(lang as LiveState['lang'])) return null;
  return { topic, input, step: message.step, lang: lang as LiveState['lang'] };
}

export function cleanPoll(message: Record<string, unknown>): LivePoll | null {
  const { choices } = message;
  if (!step(message.step)) return null;
  if (!Array.isArray(choices) || choices.length < 2 || choices.length > 6) return null;
  if (!choices.every((choice) => typeof choice === 'string' && choice.length > 0 && choice.length <= 240)) return null;
  return { step: message.step, choices: choices as string[] };
}

export function cleanCounts(message: Record<string, unknown>, choices: number): { counts: number[]; n: number } | null {
  const { counts, n } = message;
  if (!Array.isArray(counts) || counts.length !== choices || !counts.every((count) => Number.isInteger(count) && count >= 0)) return null;
  if (!Number.isInteger(n) || (n as number) < 0) return null;
  return { counts: counts as number[], n: n as number };
}

/** The share of each choice, in whole percent, for a bar. */
export function shares(counts: number[]): number[] {
  const all = counts.reduce((sum, count) => sum + count, 0);
  return counts.map((count) => (all === 0 ? 0 : Math.round((count / all) * 100)));
}

/** Why the service closed a connection for good, in words; null when it is worth trying again. */
export function closedFor(code: number): string | null {
  switch (code) {
    case 4404: return 'There is no lecture with this code. Check it against the screen.';
    case 4429: return 'This lecture is full.';
    case 4403: return 'This code belongs to another lecture.';
    case 4410: return 'The lecture has ended.';
    case 4409: return 'This lecture was opened in another tab, which now leads it.';
    case 4400: return 'The connection was closed.';
    default: return null;
  }
}

export type LinkStatus = 'connecting' | 'open' | 'retrying' | 'closed';

/**
 * A connection to a room that comes back after a dropped network, waiting a little longer each
 * time. `onOpen` runs on every connection, so a lecturer can say again what is on screen.
 */
export class Link {
  private socket: WebSocket | null = null;
  private tries = 0;
  private timer = 0;
  private over = false;

  constructor(
    private readonly room: string,
    private readonly key: string | null,
    private readonly on: {
      message: (message: Record<string, unknown>) => void;
      status: (status: LinkStatus, why?: string) => void;
      open?: () => void;
    },
  ) {
    this.connect();
  }

  private connect(): void {
    if (this.over) return;
    this.on.status(this.tries === 0 ? 'connecting' : 'retrying');
    const address = `${service().replace(/^http/, 'ws')}/room/${this.room}${this.key ? `?role=host&key=${this.key}` : ''}`;
    const socket = new WebSocket(address);
    this.socket = socket;
    socket.addEventListener('open', () => {
      this.tries = 0;
      this.on.status('open');
      this.on.open?.();
    });
    socket.addEventListener('message', (event) => {
      if (typeof event.data !== 'string' || event.data.length > 8000) return;
      try {
        const message: unknown = JSON.parse(event.data);
        if (message && typeof message === 'object' && !Array.isArray(message)) this.on.message(message as Record<string, unknown>);
      } catch { /* not for us */ }
    });
    socket.addEventListener('close', (event) => {
      if (this.socket !== socket || this.over) return;
      this.socket = null;
      const why = closedFor(event.code);
      if (why) {
        this.over = true;
        this.on.status('closed', why);
        return;
      }
      this.tries += 1;
      this.on.status('retrying');
      this.timer = window.setTimeout(() => this.connect(), Math.min(15000, 500 * 2 ** Math.min(this.tries, 5)));
    });
  }

  get open(): boolean {
    return this.socket?.readyState === WebSocket.OPEN;
  }

  send(message: Record<string, unknown>): void {
    if (this.open) this.socket!.send(JSON.stringify(message));
  }

  close(): void {
    this.over = true;
    window.clearTimeout(this.timer);
    this.socket?.close();
    this.socket = null;
  }
}
