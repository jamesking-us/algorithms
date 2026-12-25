// The run as sound: each read, comparison and write is a short note, and the pitch says which value
// or which place it touched. On an array of numbers the notes rise with the values, so a sort can be
// heard coming into order.
//
// What to play for a step is worked out here without any audio (`Score`), so that it can be tested
// and so that a film can be given the same notes as the page (`render`).

import type { ArrayState, State } from './model';
import type { TraceEvent } from './trace';

export interface Tone {
  /** Hertz. */
  freq: number;
  /** How long it lasts at 1x speed, in milliseconds. */
  ms: number;
  /** Where it sits between the left ear (-1) and the right (1). */
  pan: number;
  /** How loud, 0 to 1, before the volume of the whole player. */
  level: number;
}

/** The lowest note, G below middle C, and how many octaves the values of a run are spread over. */
const LOW = 196;
const OCTAVES = 3;
/** The furthest a note is placed to either side. */
const WIDE = 0.7;

/** Steps that only annotate the picture make no sound: a note is something the algorithm did to its data. */
const SILENT = /^(note|var|call|return|legend)$|\.(new|mark|range|pointer|extent|label|note|colour|drop|probe|pair|group|path|extend|field|clear|title)$/;

/** Fields that say where in a structure a step happened, the first found being used. */
const PLACES = ['i', 'u', 'node', 'r', 'index', 'at', 'k', 'slot', 'bucket', 'from'];

function pitch(fraction: number): number {
  const f = Number.isFinite(fraction) ? Math.max(0, Math.min(1, fraction)) : 0.5;
  return LOW * 2 ** (OCTAVES * f);
}

function within(value: number, low: number, high: number): number {
  return high > low ? (value - low) / (high - low) : 0.5;
}

interface Span { low: number; high: number }

function widen(spans: Map<string, Span>, key: string, value: unknown): void {
  if (typeof value !== 'number' || !Number.isFinite(value)) return;
  const span = spans.get(key);
  if (!span) spans.set(key, { low: value, high: value });
  else {
    span.low = Math.min(span.low, value);
    span.high = Math.max(span.high, value);
  }
}

/** What each step of one recording sounds like. */
export class Score {
  /** The smallest and largest number each structure ever holds, and the furthest place touched in it. */
  private readonly values = new Map<string, Span>();
  private readonly places = new Map<string, Span>();

  constructor(events: TraceEvent[]) {
    for (const event of events) {
      const id = String(event.id ?? '');
      widen(this.values, id, event.value);
      if (Array.isArray(event.values)) {
        for (const value of event.values.flat()) widen(this.values, id, typeof value === 'object' && value !== null ? value.value : value);
      }
      for (const field of PLACES) widen(this.places, `${id}.${field}`, event[field]);
      widen(this.places, `${id}.i`, event.j);
    }
  }

  /** The notes of one step, given the picture after it. A step that only annotates has none. */
  at(event: TraceEvent, after: State): Tone[] {
    if (SILENT.test(event.op)) return [];
    const id = String(event.id ?? '');
    const structure = after.structures[id];
    if (structure?.kind === 'array') return this.array(event, structure);

    const span = this.values.get(id);
    const field = PLACES.find((name) => typeof event[name] === 'number');
    const place = field ? this.places.get(`${id}.${field}`) : undefined;
    const where = field && place ? within(event[field], place.low, place.high) : 0.5;
    // The value touched if the step names one, otherwise the place.
    const fraction = typeof event.value === 'number' && span ? within(event.value, span.low, span.high) : where;
    const writes = /\.(set|swap|add|push|insert|append|move|splice|weight|value|keys|children|remove|pop|delete)$/.test(event.op);
    return [{ freq: pitch(fraction), ms: writes ? 150 : 100, pan: (where * 2 - 1) * WIDE, level: writes ? 0.8 : 0.55 }];
  }

  private array(event: TraceEvent, a: ArrayState): Tone[] {
    const span = this.values.get(a.id) ?? { low: a.min, high: a.max };
    const last = Math.max(1, a.items.length - 1);
    const note = (index: number, ms: number, level: number): Tone[] => {
      const item = a.items[index];
      if (!item) return [];
      return [{ freq: pitch(within(item.value, span.low, span.high)), ms, pan: ((index / last) * 2 - 1) * WIDE, level }];
    };
    switch (event.op) {
      case 'array.compare': return [...note(event.i, 110, 0.5), ...note(event.j, 110, 0.5)];
      case 'array.swap': return [...note(event.i, 170, 0.75), ...note(event.j, 170, 0.75)];
      case 'array.set': return note(event.i, 150, 0.8);
      case 'array.get': return note(event.i, 90, 0.5);
      default: return [];
    }
  }
}

// -- making the sound ---------------------------------------------------------------------

/** The loudest the whole player gets: several notes at once must not clip, and nobody asked for a siren. */
const MASTER = 0.16;
/** No note is shorter than this, in seconds, however fast the run: shorter is a click, not a pitch. */
const SHORTEST = 0.035;
/** Notes sounding at once. More than this at high speed is noise, so the rest are left out. */
const VOICES = 10;

/** Put one step's notes into an audio graph at a time. Shared by the live player and a film's sound track. */
function voice(context: BaseAudioContext, out: AudioNode, tones: Tone[], when: number, rate: number): number {
  let longest = 0;
  for (const tone of tones) {
    const seconds = Math.max(SHORTEST, tone.ms / 1000 / rate);
    const oscillator = context.createOscillator();
    oscillator.type = 'triangle';
    oscillator.frequency.value = tone.freq;
    const gain = context.createGain();
    // A quick rise and a fall to silence, so that notes neither click nor run into one another.
    gain.gain.setValueAtTime(0, when);
    gain.gain.linearRampToValueAtTime(tone.level, when + 0.006);
    gain.gain.exponentialRampToValueAtTime(0.001, when + seconds);
    oscillator.connect(gain);
    if (typeof context.createStereoPanner === 'function') {
      const panner = context.createStereoPanner();
      panner.pan.value = tone.pan;
      gain.connect(panner).connect(out);
    } else {
      gain.connect(out);
    }
    oscillator.start(when);
    oscillator.stop(when + seconds + 0.02);
    longest = Math.max(longest, seconds);
  }
  return longest;
}

function master(context: BaseAudioContext): AudioNode {
  const gain = context.createGain();
  gain.gain.value = MASTER;
  gain.connect(context.destination);
  return gain;
}

/** Plays notes as the steps happen. A browser gives a page sound only after the reader has pressed something: see `wake`. */
export class Speaker {
  private context: AudioContext | null = null;
  private out: AudioNode | null = null;
  private busyUntil: number[] = [];

  static get possible(): boolean {
    return typeof AudioContext !== 'undefined';
  }

  /** Call from a click or a key press. False if this browser has no sound to give. */
  wake(): boolean {
    if (!Speaker.possible) return false;
    try {
      this.context ??= new AudioContext();
      this.out ??= master(this.context);
      if (this.context.state === 'suspended') void this.context.resume();
      return true;
    } catch {
      return false;
    }
  }

  /** `rate` is the speed of the run: notes shorten as it quickens. */
  play(tones: Tone[], rate: number): void {
    const context = this.context;
    if (!context || !this.out || tones.length === 0) return;
    if (context.state !== 'running') {
      // A context just made is still waking: its first note is played as soon as it has.
      if (context.state === 'suspended') {
        void context.resume().then(() => {
          if (this.context === context && context.state === 'running') this.play(tones, rate);
        }, () => {});
      }
      return;
    }
    const now = context.currentTime;
    this.busyUntil = this.busyUntil.filter((end) => end > now);
    const room = VOICES - this.busyUntil.length;
    if (room <= 0) return;
    const played = tones.slice(0, room);
    const seconds = voice(context, this.out, played, now, rate);
    for (let k = 0; k < played.length; k++) this.busyUntil.push(now + seconds);
  }

  close(): void {
    void this.context?.close();
    this.context = null;
    this.out = null;
  }
}

/** The notes of a film, laid out on its clock: `cues` say at which second each step's notes begin. */
export async function render(cues: { at: number; tones: Tone[] }[], seconds: number, rate: number, sampleRate = 48000): Promise<AudioBuffer | null> {
  if (typeof OfflineAudioContext === 'undefined') return null;
  const context = new OfflineAudioContext(2, Math.max(1, Math.ceil(seconds * sampleRate)), sampleRate);
  const out = master(context);
  for (const cue of cues) voice(context, out, cue.tones, Math.max(0, cue.at), rate);
  return context.startRendering();
}
