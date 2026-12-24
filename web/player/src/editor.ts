// The editor for a topic's source in one of the languages that can be run in the browser. It is loaded
// only when a reader asks to edit: the reader changes the code, the changed code is run in the browser
// and recorded, and the player shows the recording, with the line that produced each step marked in
// the editor.

import { defaultKeymap, history, historyKeymap, indentWithTab } from '@codemirror/commands';
import { javascript } from '@codemirror/lang-javascript';
import { python } from '@codemirror/lang-python';
import { HighlightStyle, bracketMatching, indentUnit, syntaxHighlighting } from '@codemirror/language';
import { EditorState, StateEffect, StateField, type Extension } from '@codemirror/state';
import { Decoration, type DecorationSet, EditorView, drawSelection, keymap, lineNumbers } from '@codemirror/view';
import { tags } from '@lezer/highlight';

import { pythonLoaded, runPython } from './python';
import type { CodeResult } from './sandbox';
import type { Bundle } from './trace';
import { runTypeScript } from './typescript';

/** The languages a reader can edit and run. */
export type EditLang = 'python' | 'typescript';

interface Language {
  name: string;
  support: () => Extension;
  /** One level of indentation, as the site's own code in this language has it. */
  indent: string;
  /** What to say while a run is on its way. */
  waiting: () => string;
  run: (base: string, run: { topic: string; data: unknown; source: string }) => Promise<CodeResult>;
  hint: string;
}

const LANGUAGES: Record<EditLang, Language> = {
  python: {
    name: 'Python',
    support: () => python(),
    indent: '    ',
    waiting: () => (pythonLoaded() ? 'Running…' : 'Loading Python (a few seconds the first time), then running…'),
    run: runPython,
    hint: 'Change the code, then press Run (Ctrl+Enter) to watch your version.',
  },
  typescript: {
    name: 'TypeScript',
    support: () => javascript({ typescript: true }),
    indent: '  ',
    waiting: () => 'Running…',
    run: runTypeScript,
    hint: 'Change the code, then press Run (Ctrl+Enter) to watch your version. Types are not checked.',
  },
};

/** Where a reader's edited version of a topic's source is kept, in this browser only. */
function editKey(topic: string, language: EditLang): string {
  return language === 'python' ? `algoviz.code.${topic}` : `algoviz.code.${language}.${topic}`;
}

/** A change worth making to a topic's code, and what it shows. */
export interface Experiment {
  title: string;
  /** Text that occurs once in the original source, and what it becomes. */
  find: string;
  replace: string;
  change: string;
  watch: string;
  /** The change ends in an error, and the error is the lesson. */
  raises?: boolean;
}

export interface EditorHost {
  topic: string;
  language: EditLang;
  /** The address of the site's root. */
  base: string;
  /** The topic's source as the site ships it. */
  original: string;
  experiments: Experiment[];
  /** The input on the stage, which a run is given. */
  data(): unknown;
  /**
   * Put a recording on the stage, at its start or at its last step. Throws, with a message for the
   * reader, if it cannot be drawn.
   */
  show(bundle: Bundle, atEnd: boolean): void;
}

export interface Editor {
  readonly element: HTMLElement;
  /**
   * Mark the line the step on the stage came from. It is marked only while the stage shows a run of
   * the very text in the editor; `bundle` is null while the editor is out of sight.
   */
  follow(bundle: Bundle | null, step: number): void;
  focus(): void;
}

const marked = StateEffect.define<{ current: number | null; failed: number | null }>();

/** The line being run and the line an error came from. Both belong to the last run, so an edit clears them. */
const marks = StateField.define<DecorationSet>({
  create: () => Decoration.none,
  update(value, transaction) {
    if (transaction.docChanged) value = Decoration.none;
    for (const effect of transaction.effects) {
      if (!effect.is(marked)) continue;
      const doc = transaction.state.doc;
      const lines = [
        { number: effect.value.current, name: 'ap-current' },
        { number: effect.value.failed, name: 'ap-failed' },
      ].filter((line): line is { number: number; name: string } => line.number !== null && line.number >= 1 && line.number <= doc.lines);
      value = Decoration.set(
        lines.map((line) => Decoration.line({ class: line.name }).range(doc.line(line.number).from)),
        true,
      );
    }
    return value;
  },
  provide: (field) => EditorView.decorations.from(field),
});

// The colours are the page's (player.css), so the editor follows the stage and projector themes.
const look = EditorView.theme({
  '&': { height: '100%', fontSize: '0.82rem', color: 'var(--code-text)', backgroundColor: 'transparent' },
  '&.cm-focused': { outline: 'none' },
  '.cm-scroller': { fontFamily: 'var(--font-code)', fontVariantLigatures: 'none', lineHeight: '1.6', overflow: 'auto' },
  '.cm-content': { padding: '12px 0', caretColor: 'var(--accent)' },
  '.cm-line': { padding: '0 16px 0 6px', borderLeft: '3px solid transparent' },
  '.cm-line.ap-current': { backgroundColor: 'var(--line-highlight)', borderLeftColor: 'var(--accent)' },
  '.cm-line.ap-failed': { backgroundColor: 'var(--code-failed)', borderLeftColor: 'var(--code-failed-edge)' },
  // Solid, since a long line scrolled sideways passes under it.
  '.cm-gutters': { backgroundColor: 'var(--code-bg)', border: 'none', color: 'var(--muted)' },
  '.cm-lineNumbers .cm-gutterElement': { minWidth: '2.6em', padding: '0 0.6em 0 0', opacity: '0.6' },
  '.cm-cursor, .cm-dropCursor': { borderLeftColor: 'var(--accent)' },
  '&.cm-focused > .cm-scroller > .cm-selectionLayer .cm-selectionBackground, .cm-selectionBackground, .cm-content ::selection': {
    backgroundColor: 'var(--code-selection)',
  },
  '&.cm-focused .cm-matchingBracket': { backgroundColor: 'var(--code-selection)', outline: 'none' },
});

const colours = HighlightStyle.define([
  { tag: [tags.keyword, tags.operatorKeyword, tags.controlKeyword, tags.definitionKeyword, tags.moduleKeyword], color: 'var(--code-keyword)' },
  { tag: [tags.string, tags.special(tags.string)], color: 'var(--code-string)' },
  { tag: [tags.comment, tags.lineComment, tags.blockComment], color: 'var(--code-comment)' },
  { tag: [tags.number, tags.bool, tags.null, tags.self, tags.atom], color: 'var(--code-number)' },
  { tag: [tags.function(tags.variableName), tags.function(tags.propertyName), tags.definition(tags.variableName), tags.className], color: 'var(--code-call)' },
]);

/** A paragraph in which `text between backticks` is set as code. */
function prose(className: string, text: string): HTMLParagraphElement {
  const paragraph = document.createElement('p');
  if (className) paragraph.className = className;
  text.split('`').forEach((part, k) => {
    if (part === '') return;
    if (k % 2 === 0) paragraph.append(part);
    else paragraph.append(make('code', '', part));
  });
  return paragraph;
}

function make<K extends keyof HTMLElementTagNameMap>(tag: K, className: string, text = ''): HTMLElementTagNameMap[K] {
  const element = document.createElement(tag);
  if (className) element.className = className;
  if (text) element.textContent = text;
  return element;
}

export function openEditor(host: EditorHost): Editor {
  const language = LANGUAGES[host.language];
  const key = editKey(host.topic, host.language);
  let saved: string | null = null;
  try {
    saved = localStorage.getItem(key);
  } catch { /* a browser that keeps nothing still edits and runs */ }

  const element = make('div', 'ap-editor');
  const bar = make('div', 'ap-edit-bar');
  const run = make('button', 'ap-edit-run', 'Run');
  run.type = 'button';
  run.title = 'Run this code and watch it (Ctrl+Enter)';
  const reset = make('button', 'ap-edit-reset', 'Reset to original');
  reset.type = 'button';
  const status = make('span', 'ap-edit-status');
  status.setAttribute('role', 'status');
  bar.append(run, reset, status);
  const frame = make('div', 'ap-edit-code');
  const printed = make('pre', 'ap-edit-output');
  printed.hidden = true;

  const say = (message: string, failed = false) => {
    status.textContent = message;
    status.classList.toggle('ap-failed', failed);
  };

  /** Pixels kept free above the bar: a phone's clock and camera can lie over the top of the page. */
const ABOVE = 64;
/** Pixels kept free under the line being typed: a phone floats its own buttons over the page there. */
const BELOW = 72;

/**
 * Opening a phone's keyboard scrolls the page to the line being typed, which can take the bar with
 * Run on it off the top. Once the keyboard is up, bring the bar back as far as that line stays in view.
 */
function keepInView(element: HTMLElement, bar: HTMLElement, caret: () => { bottom: number } | null): void {
  const seen = window.visualViewport;
  if (!seen || !window.matchMedia('(pointer: coarse)').matches) return;
  let [height, timers] = [seen.height, [] as number[]];
  const reveal = () => {
    const line = caret();
    if (!line || seen.scale > 1.01 || !element.contains(document.activeElement)) return;
    const missing = seen.offsetTop + ABOVE - bar.getBoundingClientRect().top;
    const room = seen.offsetTop + seen.height - BELOW - line.bottom;
    const by = Math.min(missing, room);
    if (by > 1) window.scrollBy({ top: -by, behavior: 'instant' });
  };
  seen.addEventListener('resize', () => {
    const opened = seen.height < height - 100;
    height = seen.height;
    if (!opened) return;
    // The browser goes on scrolling while the keyboard slides in, so look once more after it.
    timers.forEach((timer) => window.clearTimeout(timer));
    timers = [150, 600].map((wait) => window.setTimeout(reveal, wait));
  });
}

/** The text in the editor, the text of the run the marks belong to, and the marks. */
  let text = saved ?? host.original;
  let current: number | null = null;
  let failed: number | null = null;
  let saving = 0;
  let running = false;

  const mark = (scroll: number | null = null) => {
    view.dispatch({ effects: marked.of({ current, failed }) });
    if (scroll === null || scroll < 1 || scroll > view.state.doc.lines) return;
    // Keep the line in view by moving the editor's own scroller only: the page must not jump.
    const block = view.lineBlockAt(view.state.doc.line(scroll).from);
    const scroller = view.scrollDOM;
    const margin = scroller.clientHeight * 0.25;
    if (block.top < scroller.scrollTop + margin || block.bottom > scroller.scrollTop + scroller.clientHeight - margin) {
      scroller.scrollTop = block.top - scroller.clientHeight / 2;
    }
  };

  const changed = () => {
    text = view.state.doc.toString();
    [current, failed] = [null, null];
    reset.disabled = text === host.original;
    if (!running) say('Changed. Press Run to watch it.');
    window.clearTimeout(saving);
    saving = window.setTimeout(() => {
      try {
        if (text === host.original) localStorage.removeItem(key);
        else localStorage.setItem(key, text);
      } catch { /* nothing is kept; the edit still runs */ }
      element.dispatchEvent(new CustomEvent('ap-edited', { bubbles: true, detail: text !== host.original }));
    }, 300);
  };

  const start = async () => {
    if (running) return;
    const data = host.data();
    if (data === undefined) {
      say('Wait for the animation to load, then run.', true);
      return;
    }
    const source = text;
    running = true;
    run.disabled = true;
    say(language.waiting());
    const result = await language.run(host.base, { topic: host.topic, data, source });
    running = false;
    run.disabled = false;
    printed.hidden = !result.output;
    printed.textContent = result.output ? `Printed:\n${result.output}` : '';

    const steps = result.bundle?.events.length ?? 0;
    let drawn = false;
    if (result.bundle && steps > 0) {
      result.bundle.source = source;
      try {
        // After an error, the stage shows where the run had got to.
        host.show(result.bundle, !!result.error);
        drawn = true;
      } catch (error) {
        if (!result.error) {
          say(`Your code ran, but what it recorded could not be drawn: ${(error as Error).message}`, true);
          return;
        }
      }
    }
    if (result.error) {
      const line = result.line && text === source ? result.line : null;
      failed = line;
      mark(line);
      const message = /[.!?]$/.test(result.error) ? result.error : `${result.error}.`;
      const before = steps === 1 ? 'The one step before it is on the stage.' : `The ${steps} steps before it are on the stage.`;
      say(`${result.line ? `Line ${result.line}: ` : ''}${message}${drawn ? ` ${before}` : ''}`, true);
    } else if (steps === 0) {
      say('Your code ran but recorded nothing to draw. Keep the lines that use t and the structures made from it.', true);
    } else {
      say(`Recorded ${steps} steps from your code. Press play.`);
    }
  };

  const view = new EditorView({
    parent: frame,
    state: EditorState.create({
      doc: text,
      extensions: [
        lineNumbers(),
        history(),
        drawSelection(),
        bracketMatching(),
        language.support(),
        syntaxHighlighting(colours),
        indentUnit.of(language.indent),
        EditorState.tabSize.of(language.indent.length),
        keymap.of([
          { key: 'Mod-Enter', run: () => (void start(), true) },
          indentWithTab,
          ...defaultKeymap,
          ...historyKeymap,
        ]),
        marks,
        look,
        EditorView.contentAttributes.of({
          'aria-label': `${language.name} source, editable. Press Escape and then Tab to leave the editor.`,
          spellcheck: 'false',
          autocapitalize: 'off',
        }),
        EditorView.updateListener.of((update) => update.docChanged && changed()),
      ],
    }),
  });

  run.addEventListener('click', () => void start());
  reset.addEventListener('click', () => {
    // An ordinary change, so undo brings the reader's version back.
    view.dispatch({ changes: { from: 0, to: view.state.doc.length, insert: host.original } });
    say('Back to the original. Undo brings your version back.');
    view.focus();
  });
  reset.disabled = text === host.original;
  keepInView(element, bar, () => view.coordsAtPos(view.state.selection.main.head));

  element.append(bar);
  if (host.experiments.length > 0) element.append(tries(host.experiments));
  element.append(frame, printed);
  say(saved !== null && saved !== host.original
    ? 'Your changes from last time are back. Press Run to watch them.'
    : language.hint);

  /** The list of changes worth making, each with a button that makes it. */
  function tries(experiments: Experiment[]): HTMLElement {
    const panel = make('details', 'ap-tries');
    panel.append(make('summary', '', `Things to try (${experiments.length})`));
    const list = make('ol', '');
    for (const experiment of experiments) {
      const item = make('li', '');
      const apply = make('button', '', 'Make this change');
      apply.type = 'button';
      apply.addEventListener('click', () => {
        const at = text.indexOf(experiment.find);
        if (at < 0 || text.indexOf(experiment.find, at + 1) >= 0) {
          say(
            text.includes(experiment.replace)
              ? 'That change is already made. Press Run to watch it.'
              : 'That part of the code is no longer as it was. Reset to the original, then make the change.',
            !text.includes(experiment.replace),
          );
          return;
        }
        view.dispatch({
          changes: { from: at, to: at + experiment.find.length, insert: experiment.replace },
          selection: { anchor: at, head: at + experiment.replace.length },
        });
        mark(view.state.doc.lineAt(at).number);
        view.focus();
      });
      const look = make('details', 'ap-try-watch');
      look.append(make('summary', '', 'What to look for'), prose('', experiment.watch));
      item.append(make('strong', '', experiment.title), prose('', experiment.change), apply, look);
      list.append(item);
    }
    panel.append(list);
    return panel;
  }

  return {
    element,
    follow(bundle, step) {
      const from = bundle ? bundle.source ?? host.original : null;
      const line = bundle && from === text && step >= 1 ? bundle.lines[host.language]?.[step - 1] ?? null : null;
      if (line === current) return;
      current = line || null;
      mark(current);
    },
    focus: () => view.focus(),
  };
}
