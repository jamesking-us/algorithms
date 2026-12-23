// Types for trace bundles. The format itself is specified in spec/trace-v1.md.

export type Lang = 'python' | 'cpp' | 'csharp' | 'java' | 'typescript' | 'go' | 'rust' | 'c';

export const LANGS: Lang[] = ['python', 'cpp', 'csharp', 'java', 'typescript', 'go', 'rust', 'c'];

export const LANG_NAMES: Record<Lang, string> = {
  python: 'Python',
  cpp: 'C++',
  csharp: 'C#',
  java: 'Java',
  typescript: 'TypeScript',
  go: 'Go',
  rust: 'Rust',
  c: 'C',
};

export interface TraceEvent {
  op: string;
  // eslint-disable-next-line @typescript-eslint/no-explicit-any
  [field: string]: any;
}

/** What the site ships for one topic and input: the events plus each language's line numbers. */
export interface Bundle {
  topic: string;
  input: string;
  /** The input the run was given, as the topic's `run` function received it. */
  data?: unknown;
  events: TraceEvent[];
  lines: Partial<Record<Lang, number[]>>;
  /** For a run of code the reader edited: that text, which the line numbers of its language refer to. */
  source?: string;
}
