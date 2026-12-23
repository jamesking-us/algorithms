// A lecture is a playlist: stops in teaching order, each a topic at a chosen input, step and
// language, with a note for whoever is presenting. There are no accounts: a lecture is kept in the
// browser that makes it, and it is shared as a link that holds the whole lecture.
//
// This file runs in the browser and at build time, so it uses nothing from either alone.

export interface Stop {
  /** A topic id, such as `graphs/dijkstra`. */
  topic: string;
  input?: string;
  step?: number;
  lang?: string;
  note?: string;
}

export interface Lecture {
  title: string;
  stops: Stop[];
}

/** Where the lecture a reader is putting together is kept, in their browser. */
export const LECTURE_KEY = 'algoviz.lecture';

export const MOST_STOPS = 200;
const LONGEST_NOTE = 600;
const LONGEST_TITLE = 120;
const LANGUAGES = ['python', 'cpp', 'csharp', 'java', 'typescript', 'go', 'rust', 'c'];
const TOPIC = /^[a-z0-9-]+\/[a-z0-9-]+$/;
const NAME = /^[A-Za-z0-9_-]{1,80}$/;

/**
 * A lecture made safe to use, whatever it was read from: a link can be written by anyone, so every
 * field is checked, and anything that is not what it should be is dropped. Null if nothing is left.
 */
export function cleanLecture(value: unknown): Lecture | null {
  if (!value || typeof value !== 'object') return null;
  const raw = value as { title?: unknown; stops?: unknown };
  if (!Array.isArray(raw.stops)) return null;
  const stops: Stop[] = [];
  for (const entry of raw.stops.slice(0, MOST_STOPS)) {
    if (!entry || typeof entry !== 'object') continue;
    const { topic, input, step, lang, note } = entry as Record<string, unknown>;
    if (typeof topic !== 'string' || !TOPIC.test(topic)) continue;
    const stop: Stop = { topic };
    if (typeof input === 'string' && NAME.test(input)) stop.input = input;
    if (typeof step === 'number' && Number.isInteger(step) && step > 0 && step < 1e6) stop.step = step;
    if (typeof lang === 'string' && LANGUAGES.includes(lang)) stop.lang = lang;
    if (typeof note === 'string' && note.trim() !== '') stop.note = note.trim().slice(0, LONGEST_NOTE);
    stops.push(stop);
  }
  const title = typeof raw.title === 'string' ? raw.title.trim().slice(0, LONGEST_TITLE) : '';
  return { title, stops };
}

/** The lecture as the text that goes in a link: compact JSON, in the URL-safe form of base64. */
export function encodeLecture(lecture: Lecture): string {
  const rows = lecture.stops.map((stop) => {
    const row: (string | number)[] = [stop.topic, stop.input ?? '', stop.step ?? 0, stop.lang ?? '', stop.note ?? ''];
    while (row.length > 1 && (row[row.length - 1] === '' || row[row.length - 1] === 0)) row.pop();
    return row;
  });
  const bytes = new TextEncoder().encode(JSON.stringify([1, lecture.title, rows]));
  let binary = '';
  for (const byte of bytes) binary += String.fromCharCode(byte);
  return btoa(binary).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
}

/** The lecture a link holds, or null if the text is not one. */
export function decodeLecture(text: string): Lecture | null {
  try {
    const binary = atob(text.replace(/-/g, '+').replace(/_/g, '/'));
    const bytes = Uint8Array.from(binary, (char) => char.charCodeAt(0));
    const parsed: unknown = JSON.parse(new TextDecoder('utf-8', { fatal: true }).decode(bytes));
    if (!Array.isArray(parsed) || parsed[0] !== 1 || !Array.isArray(parsed[2])) return null;
    return cleanLecture({
      title: parsed[1],
      stops: parsed[2].map((row: unknown) =>
        Array.isArray(row) ? { topic: row[0], input: row[1], step: row[2], lang: row[3], note: row[4] } : null,
      ),
    });
  } catch {
    return null;
  }
}

/** The address of the player for a stop, under the site's root `base`. */
export function stopAddress(base: string, stop: Stop): string {
  const params = new URLSearchParams();
  if (stop.input) params.set('input', stop.input);
  params.set('step', String(stop.step ?? 0));
  if (stop.lang) params.set('lang', stop.lang);
  return `${base}embed/${stop.topic}/#${params}`;
}

/** A list with the entry at `from` moved to `to`. */
export function moved<T>(list: T[], from: number, to: number): T[] {
  const out = list.slice();
  if (from < 0 || from >= out.length || to < 0 || to >= out.length) return out;
  out.splice(to, 0, ...out.splice(from, 1));
  return out;
}
