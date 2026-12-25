// <algo-player>: plays a trace on the stage, in step with the source code.
//
//   <algo-player topic="sorting/quicksort" traces="/traces" inputs='[{"id":"random-16","title":"Random"}]'>
//     <div class="ap-source" data-lang="python"> ...highlighted source, one .line per line... </div>
//   </algo-player>

import './player.css';

import { longestNames, treeFrames } from './forest';
import { inspect, tone, type Finding, type Rule } from './invariant';
import { Model, type State, type TextState } from './model';
import { captions, describe, longestCaptions } from './narrate';
import { GAP, question, type Question } from './quiz';
import type { Caption, FilmOptions, Sink } from './film';
import { BAR, picture, snapshot, stageRules } from './snapshot';
import { Score, Speaker, render, type Tone } from './sound';
import { Narrator, sayingTime } from './speech';
import { spoken } from './spoken';
import { Tray } from './panels';
import { ArrayView } from './scenes/array';
import { HeapView } from './scenes/heap';
import { BucketsView, bucketWords } from './scenes/buckets';
import { GraphView } from './scenes/graph';
import { GridView } from './scenes/grid';
import { NetView } from './scenes/net';
import { NodesView } from './scenes/nodes';
import { PlaneView } from './scenes/plane';
import { PegsView } from './scenes/pegs';
import { PlotView } from './scenes/plot';
import { TextView } from './scenes/text';
import { Stage, type SceneView } from './stage';
import { sampleValues } from './table';
import { clampSplit, fitSplit, splitAt, SPLIT_KEY, SPLIT_MAX, SPLIT_MIN, SPLIT_STEP } from './split';
import { STATE_NAMES, THEMES, type Theme } from './theme';
import type { EditLang, Editor } from './editor';
import { LANG_NAMES, LANGS, type Bundle, type Lang, type TraceEvent } from './trace';

/** The caption before the first step. */
const OPENING = 'Press play, or step forward with the → key.';

/** Milliseconds each kind of event stays on screen at 1x speed. */
const DURATIONS: Record<string, number> = {
  'array.compare': 520, 'array.swap': 640, 'array.set': 520, 'array.get': 400,
  'array.mark': 340, 'array.range': 300, 'array.pointer': 340, 'array.extent': 420,
  'graph.inspect': 560, 'graph.node': 440, 'graph.edge': 400, 'graph.value': 340, 'graph.weight': 520, 'graph.label': 420,
  'grid.inspect': 300, 'grid.get': 420, 'grid.set': 460, 'grid.text': 460, 'grid.add_row': 460, 'grid.mark': 300,
  'plane.field': 1400, 'plane.add': 420, 'plane.move': 520, 'plane.remove': 520, 'plane.mark': 300,
  'plane.probe': 340, 'plane.pair': 480, 'plane.group': 320, 'plane.path': 520, 'plane.extend': 380, 'plot.add': 300,
  'net.weights': 700, 'net.activate': 800, 'net.error': 800, 'net.clear': 300,
  'text.get': 400, 'text.compare': 560, 'text.align': 640, 'text.append': 460, 'text.splice': 520,
  'text.mark': 320, 'text.range': 300, 'text.pointer': 340, 'pegs.move': 760, 'nodes.note': 280, 'nodes.colour': 520, 'nodes.keys': 620, 'nodes.children': 620,
  call: 320, return: 240, var: 280, note: 1100,
};
const DEFAULT_DURATION = 420;
const SPEEDS = [0.25, 0.5, 1, 2, 4, 8];
/** Where the tab keeps whether sound and the voice are on. */
const SOUND_KEY = 'algoviz.sound';
const VOICE_KEY = 'algoviz.voice';
const WATCH_KEY = 'algoviz.invariants';
/** The id the input list gives to a run of the reader's own input. */
const CUSTOM = 'custom';

/** The languages the browser can run, which the reader can edit. */
const EDITED = new Set<Lang>(['python', 'typescript']);

/** Events that only annotate the picture. Lines that emit nothing else are instrumentation. */
const ANNOTATIONS = new Set([
  'note', 'var', 'call', 'return', 'array.mark', 'array.range', 'array.pointer', 'array.extent',
  'graph.node', 'graph.edge', 'graph.value', 'graph.label', 'grid.mark', 'nodes.mark', 'nodes.note', 'nodes.colour', 'nodes.pointer', 'nodes.drop', 'buckets.mark',
  'plane.mark', 'plane.probe', 'plane.pair', 'plane.path', 'plane.extend', 'plane.field', 'plot.add',
  'net.weights', 'net.activate', 'net.error', 'net.clear', 'legend',
  'text.mark', 'text.range', 'text.pointer',
]);

const ICONS = {
  start: '<rect x="5" y="5" width="2.6" height="14" rx="0.6"/><path d="M19 5l-9 7 9 7z"/>',
  back: '<path d="M15 5l-8 7 8 7z"/>',
  play: '<path d="M8 5l11 7-11 7z"/>',
  pause: '<path d="M7 5h4v14H7zM13 5h4v14h-4z"/>',
  forward: '<path d="M9 5l8 7-8 7z"/>',
  end: '<rect x="16.4" y="5" width="2.6" height="14" rx="0.6"/><path d="M5 5l9 7-9 7z"/>',
  quiz: '<path d="M9 9a3 3 0 1 1 4.2 2.7c-.8.4-1.2 1-1.2 1.8v.5" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"/><circle cx="12" cy="17.6" r="1.2"/><circle cx="12" cy="12" r="10" fill="none" stroke="currentColor" stroke-width="2"/>',
  theme: '<circle cx="12" cy="12" r="4"/><path d="M12 2v3M12 19v3M2 12h3M19 12h3M5 5l2 2M17 17l2 2M19 5l-2 2M7 17l-2 2" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"/>',
  film: '<rect x="3.5" y="5.5" width="17" height="13" rx="2.5" fill="none" stroke="currentColor" stroke-width="2"/><path d="M10 9.2v5.6l5-2.8z" fill="currentColor"/>',
  snap: '<path d="M4 8h3l2-3h6l2 3h3v11H4z" fill="none" stroke="currentColor" stroke-width="2" stroke-linejoin="round"/><circle cx="12" cy="13" r="3.4" fill="none" stroke="currentColor" stroke-width="2"/>',
  invariant: '<path d="M12 3.2l7 2.6v5.4c0 4.4-2.9 7.9-7 9.6-4.1-1.7-7-5.2-7-9.6V5.8z" fill="none" stroke="currentColor" stroke-width="2" stroke-linejoin="round"/><path d="M8.8 11.8l2.3 2.3 4.2-4.6" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>',
  sound: '<path d="M4 9.5h3.2L12 5.5v13l-4.8-4H4z"/><path d="M15.5 9a4.2 4.2 0 0 1 0 6M18 6.5a7.8 7.8 0 0 1 0 11" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"/>',
  voice: '<path d="M4 5.5h16v10.5h-8.5L7 20v-4H4z" fill="none" stroke="currentColor" stroke-width="2" stroke-linejoin="round"/><path d="M8 9.4h8M8 12.4h5" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"/>',
  full: '<path d="M4 9V4h5M15 4h5v5M20 15v5h-5M9 20H4v-5" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>',
};

function icon(name: keyof typeof ICONS): string {
  return `<svg viewBox="0 0 24 24" width="18" height="18" fill="currentColor" aria-hidden="true">${ICONS[name]}</svg>`;
}

/**
 * Pixels per world unit at which a view of this kind is comfortable to read, for views that do
 * not say so themselves. A plane or a chart is read as a picture, so it asks for a width in pixels.
 */
function readableFor(kind: string, view: SceneView): number | undefined {
  switch (kind) {
    case 'graph': return 26;
    case 'array': return 28;
    case 'net': return 30;
    case 'plane': return 340 / view.size().width;
    case 'plot': return 260 / view.size().width;
    default: return undefined;
  }
}

function currentTheme(): Theme {
  return THEMES[document.documentElement.dataset.theme === 'projector' ? 'projector' : 'stage'];
}

/** A stage narrower than this, in pixels, has the key to its colours above it instead of on it. */
const LEGEND_ROOM = 520;

export class AlgoPlayer extends HTMLElement {
  /** Why nothing can be drawn in this browser, if that is so. */
  private broken = '';
  private stage!: Stage;
  private tray: Tray | null = null;
  private model: Model | null = null;
  private bundle: Bundle | null = null;
  private views: { id: string; view: SceneView }[] = [];
  private state!: State;
  private step = 0;
  private playing = false;
  /** The longest captions of the run on screen, for the height they need. */
  private longest: string[] = [];
  /** Another player this one goes in step with, and which of the two keeps the time. */
  private partner: AlgoPlayer | null = null;
  private leads = false;
  private speed = 1;
  private elapsed = 0;
  private lastFrame = 0;
  private snap = true;
  private language: Lang = 'python';
  private input = '';
  private sources = new Map<Lang, HTMLElement>();
  private currentLine: HTMLElement | null = null;
  private frameHandle = 0;
  /** The last recording made in the browser from the reader's own input, if any. */
  private custom: Bundle | null = null;
  /** The editor for each language the reader has asked to edit, and the languages whose editor is open. */
  private readonly editors = new Map<Lang, Editor>();
  private readonly editing = new Set<Lang>();
  /** A film is being made: its frames are drawn at its own pace, and the clock's frames are not drawn. */
  private filming = false;
  private readonly reducedMotion = window.matchMedia('(prefers-reduced-motion: reduce)');
  private themeObserver: MutationObserver | null = null;
  private resizeObserver: ResizeObserver | null = null;

  private el!: {
    stage: HTMLElement; legend: HTMLElement; message: HTMLElement; empty: HTMLElement; stepNo: HTMLElement; caption: HTMLElement;
    tray: HTMLElement; scrub: HTMLInputElement; play: HTMLButtonElement; input: HTMLSelectElement;
    speed: HTMLSelectElement; tabs: HTMLElement; code: HTMLElement; dim: HTMLInputElement; edit: HTMLButtonElement;
    quiz: HTMLElement; quizChoices: HTMLElement; quizScore: HTMLElement; quizToggle: HTMLButtonElement;
    spoken: HTMLElement; said: HTMLElement;
  };

  // "Predict the next step": the question on screen, the next step a question may be asked at, and the score.
  private quizzing = false;
  private asking: Question | null = null;
  private askFrom = 0;
  private score = { right: 0, asked: 0 };
  private resumeAfterAnswer = false;

  // The run as sound, and the captions read aloud. Both stay on from page to page until the tab is closed.
  private notes: Score | null = null;
  /** What stays true while this topic runs, from the catalog, and whether it is being shown. */
  private rules: Rule[] = [];
  private watching = false;
  /** The state the run on stage ends in, which some rules are held against. */
  private ending: State | null = null;
  private speaker: Speaker | null = null;
  private narrator: Narrator | null = null;
  /** The step whose caption was last given to the voice, so that it is not said twice. */
  private said: number | null = null;

  connectedCallback(): void {
    if (this.el) return;
    const inputs: { id: string; title: string }[] = JSON.parse(this.getAttribute('inputs') ?? '[]');
    const adopted = Array.from(this.querySelectorAll<HTMLElement>('.ap-source'));

    this.insertAdjacentHTML('afterbegin', `
      <div class="ap-main">
        <div class="ap-stage">
          <div class="ap-legend"></div>
          <div class="ap-message" role="status">Loading…</div>
          <div class="ap-waiting" aria-hidden="true" hidden></div>
        </div>
        <div class="ap-quiz" hidden>
          <div class="ap-quiz-card" role="group" aria-label="Predict the next step">
            <div class="ap-quiz-head">
              <strong>What happens next?</strong><span class="ap-quiz-score"></span>
              <button type="button" class="ap-quiz-stop" data-do="quiz" title="Stop asking (Q)">Stop asking</button>
            </div>
            <div class="ap-quiz-choices"></div>
          </div>
        </div>
        <div class="ap-spoken ap-unseen"></div>
        <div class="ap-said ap-unseen" role="status"></div>
        <ul class="ap-invariants" aria-label="What stays true" hidden></ul>
        <div class="ap-caption"><span class="ap-stepno"></span><span class="ap-text" aria-live="polite"></span></div>
        <div class="ap-transport">
          <div class="ap-buttons">
            <button type="button" data-do="start" aria-label="Back to the start" title="Back to the start (Home)">${icon('start')}</button>
            <button type="button" data-do="back" aria-label="Step back" title="Step back (←)">${icon('back')}</button>
            <button type="button" data-do="play" class="ap-play" aria-label="Play or pause" title="Play or pause (Space)">${icon('play')}</button>
            <button type="button" data-do="forward" aria-label="Step forward" title="Step forward (→)">${icon('forward')}</button>
            <button type="button" data-do="end" aria-label="Jump to the end" title="Jump to the end (End)">${icon('end')}</button>
          </div>
          <input class="ap-scrub" type="range" min="0" max="0" value="0" step="1" aria-label="Step">
          <label class="ap-field">Speed
            <select class="ap-speed">${SPEEDS.map((s) => `<option value="${s}"${s === 1 ? ' selected' : ''}>${s}×</option>`).join('')}</select>
          </label>
          <label class="ap-field ap-field-input">Input
            <select class="ap-input">${inputs.map((i) => `<option value="${i.id}">${i.title}</option>`).join('')}</select>
          </label>
          <div class="ap-tools">
          <button type="button" data-do="quiz" class="ap-quiz-toggle" aria-pressed="false" aria-label="Predict the next step" title="Predict the next step: stop every few steps and ask what happens next (Q)">${icon('quiz')}</button>
          <button type="button" data-do="invariant" class="ap-toggle" aria-pressed="false" aria-label="Show what stays true" title="Show what stays true at every step: the invariant, checked against the picture (I)" hidden>${icon('invariant')}</button>
          <button type="button" data-do="sound" class="ap-toggle" aria-pressed="false" aria-label="Sound" title="Sound: hear each step as a note, higher for a larger value (M)">${icon('sound')}</button>
          <button type="button" data-do="narrate" class="ap-toggle" aria-pressed="false" aria-label="Read the captions aloud" title="Read the captions aloud; the run waits for the voice (N)">${icon('voice')}</button>
          <button type="button" data-do="snap" aria-label="Save this step as an image" title="Save this step as an image for slides (S)">${icon('snap')}</button>
          <button type="button" data-do="film" aria-label="Save a video of this run" title="Save a video of this run, for slides (V)">${icon('film')}</button>
          <button type="button" data-do="theme" aria-label="Switch between stage and projector themes" title="Switch between stage and projector themes (T)">${icon('theme')}</button>
          <button type="button" data-do="full" aria-label="Lecture mode" title="Lecture mode: full screen (F)">${icon('full')}</button>
          </div>
        </div>
      </div>
      <div class="ap-divider" role="separator" aria-orientation="vertical" tabindex="0"
        aria-label="Width of the source panel" aria-valuemin="${SPLIT_MIN}" aria-valuemax="${SPLIT_MAX}"
        title="Drag to resize the source panel; double-click to reset"></div>
      <div class="ap-side">
      <aside class="ap-code">
        <div class="ap-code-head">
          <div class="ap-tabs" role="tablist"></div>
          <button type="button" class="ap-edit" data-do="edit" aria-pressed="false" hidden
            title="Change the Python code and watch your version run, here in the browser">Edit and run</button>
          <label class="ap-dim" title="Fade the lines that only annotate the picture"><input type="checkbox"> Fade instrumentation</label>
        </div>
        <div class="ap-sources"></div>
      </aside>
      <div class="ap-tray"></div>
      </div>
    `);

    const q = <T extends HTMLElement>(selector: string) => this.querySelector<T>(selector)!;
    this.el = {
      stage: q('.ap-stage'), legend: q('.ap-legend'), message: q('.ap-message'), empty: q('.ap-waiting'), stepNo: q('.ap-stepno'),
      caption: q('.ap-text'), tray: q('.ap-tray'), scrub: q<HTMLInputElement>('.ap-scrub'),
      play: q<HTMLButtonElement>('.ap-play'), input: q<HTMLSelectElement>('.ap-input'),
      speed: q<HTMLSelectElement>('.ap-speed'), tabs: q('.ap-tabs'), code: q('.ap-sources'),
      dim: q<HTMLInputElement>('.ap-dim input'),
      edit: q<HTMLButtonElement>('.ap-edit'),
      quiz: q('.ap-quiz'), quizChoices: q('.ap-quiz-choices'), quizScore: q('.ap-quiz-score'),
      quizToggle: q<HTMLButtonElement>('.ap-quiz-toggle'),
      spoken: q('.ap-spoken'), said: q('.ap-said'),
    };

    for (const source of adopted) {
      const lang = source.dataset.lang as Lang;
      this.sources.set(lang, source);
      this.el.code.append(source);
      const tab = document.createElement('button');
      tab.type = 'button';
      tab.role = 'tab';
      tab.dataset.lang = lang;
      tab.textContent = LANG_NAMES[lang];
      tab.addEventListener('click', () => this.setLang(lang));
      this.el.tabs.append(tab);
    }

    this.setUpDivider(q('.ap-divider'));

    try {
      this.stage = new Stage(this.el.stage, currentTheme());
    } catch {
      // The code can still be read.
      this.broken = 'The animation needs WebGL, which this browser does not have or has turned off. Another browser, or turning on graphics acceleration in this one\'s settings, should bring it back.';
      this.el.message.textContent = this.broken;
      this.setLang(this.sources.keys().next().value ?? 'python');
      this.el.edit.hidden = true;
      return;
    }
    // The key covers the top of the stage only while it is on it (see placeLegend).
    this.stage.headroom = () =>
      !this.el.legend.classList.contains('ap-legend-out') && this.el.legend.offsetHeight > 0 ? this.el.legend.offsetHeight + 12 : 0;
    this.themeObserver = new MutationObserver(() => this.stage.setTheme(currentTheme()));
    this.themeObserver.observe(document.documentElement, { attributes: true, attributeFilter: ['data-theme'] });

    this.addEventListener('click', (event) => {
      const button = (event.target as HTMLElement).closest<HTMLElement>('[data-do]');
      if (button) this.command(button.dataset.do!);
    });
    this.el.scrub.addEventListener('input', () => {
      this.pause();
      this.goTo(Number(this.el.scrub.value), true);
    });
    this.el.speed.addEventListener('change', () => {
      this.speed = Number(this.el.speed.value);
      this.writeHash();
    });
    this.el.input.addEventListener('change', () => void this.load(this.el.input.value, 0));
    this.el.dim.addEventListener('change', () => this.el.code.classList.toggle('ap-dimmed', this.el.dim.checked));
    try {
      this.rules = JSON.parse(this.getAttribute('invariants') ?? '[]');
    } catch {
      this.rules = [];
    }
    q('[data-do="invariant"]').hidden = this.rules.length === 0;
    if (this.rules.length > 0 && !this.compact && localStorage.getItem(WATCH_KEY) === '1') this.setWatching(true);
    q('[data-do="sound"]').hidden = !Speaker.possible;
    q('[data-do="narrate"]').hidden = !Narrator.possible;
    if (!this.compact) {
      // Neither can start before the reader has pressed something, so they begin with the first command.
      if (sessionStorage.getItem(SOUND_KEY) === '1') this.setSound(true, false);
      if (sessionStorage.getItem(VOICE_KEY) === '1') this.setNarration(true, false);
    }
    // A compact player is one of several on a page: the page drives it, and the address belongs to the page.
    if (!this.compact) {
      document.addEventListener('keydown', this.onKey);
      document.addEventListener('fullscreenchange', this.onFullscreen);
      window.addEventListener('hashchange', this.onHash);
    }

    const hash = this.compact ? { input: this.getAttribute('input') ?? undefined } as ReturnType<AlgoPlayer['readHash']> : this.readHash();
    const stored = localStorage.getItem('algoviz.lang') as Lang | null;
    this.setLang(hash.lang ?? (stored && this.sources.has(stored) ? stored : (this.sources.keys().next().value ?? 'python')));
    if (hash.speed && SPEEDS.includes(hash.speed)) {
      this.speed = hash.speed;
      this.el.speed.value = String(hash.speed);
    }
    const first = inputs.some((i) => i.id === hash.input) ? hash.input! : inputs[0]?.id;
    if (first) void this.load(first, hash.step ?? 0);

    this.lastFrame = performance.now();
    this.frameHandle = requestAnimationFrame(this.frame);
  }

  disconnectedCallback(): void {
    cancelAnimationFrame(this.frameHandle);
    document.removeEventListener('keydown', this.onKey);
    document.removeEventListener('fullscreenchange', this.onFullscreen);
    this.setFilled(false);
    this.partner = null;
    window.removeEventListener('hashchange', this.onHash);
    this.themeObserver?.disconnect();
    this.resizeObserver?.disconnect();
    this.narrator?.stop();
    this.speaker?.close();
    this.speaker = null;
  }

  // -- the divider between the stage and the source -------------------------------------

  /** Set the source panel's share; `keep` stores it as the reader's choice, and null goes back to fitting. */
  private applySplit: (share: number | null, keep: boolean) => void = () => {};

  /**
   * Until the reader moves the divider, widen the source panel to show its longest line, as far as
   * FIT_MAX allows. On a wide screen that shows the whole program with no sideways scrolling.
   */
  private fitCode(): void {
    if (this.compact || localStorage.getItem(SPLIT_KEY) !== null || this.classList.contains('ap-resizing')) return;
    if (window.matchMedia('(max-width: 960px)').matches) return;
    const source = this.sources.get(this.language);
    const pre = source?.querySelector<HTMLElement>('pre');
    const code = this.querySelector<HTMLElement>('.ap-code');
    if (!source || !pre || !code || source.hidden) return;
    // The longest line, measured apart from the panel's present width, plus what frames it.
    pre.style.width = 'max-content';
    const lines = pre.getBoundingClientRect().width;
    pre.style.width = '';
    const frame = code.offsetWidth - code.clientWidth + (source.offsetWidth - source.clientWidth) + 2;
    const style = getComputedStyle(this);
    const width = this.clientWidth - parseFloat(style.paddingLeft) - parseFloat(style.paddingRight);
    const base = this.filled ? 38 : 42;
    const share = fitSplit(lines + frame, width, base);
    this.applySplit(share === base ? null : share, false);
  }

  /**
   * On a narrow stage (a phone) the key to the colours goes above the stage: on it, a key of two or
   * three lines would cover a third of a drawing that is already small.
   */
  private placeLegend(): void {
    const out = this.el.stage.clientWidth < LEGEND_ROOM;
    if (out === this.el.legend.classList.contains('ap-legend-out')) return;
    this.el.legend.classList.toggle('ap-legend-out', out);
    if (out) this.el.stage.before(this.el.legend);
    else this.el.stage.prepend(this.el.legend);
    this.stage.layout();
  }

  /** Let the reader drag the divider, or move it with the arrow keys, and remember where they left it. */
  private setUpDivider(divider: HTMLElement): void {
    const apply = (share: number | null, keep: boolean) => {
      if (share === null) {
        this.style.removeProperty('--ap-code-width');
        divider.removeAttribute('aria-valuenow');
        if (keep) {
          localStorage.removeItem(SPLIT_KEY);
          this.fitCode();
        }
        return;
      }
      this.style.setProperty('--ap-code-width', `${share}%`);
      divider.setAttribute('aria-valuenow', String(share));
      if (keep) localStorage.setItem(SPLIT_KEY, String(share));
    };
    this.applySplit = apply;
    /** The share on screen now, measured, so the keys work before anything has been stored. */
    const current = () => {
      const whole = this.getBoundingClientRect().width;
      const code = this.querySelector<HTMLElement>('.ap-code')!.getBoundingClientRect().width;
      return whole > 0 ? (code / whole) * 100 : SPLIT_MIN;
    };
    apply(clampSplit(localStorage.getItem(SPLIT_KEY)), false);

    // Refit when the player changes width (a resized window, lecture mode) and once the code font is in.
    let lastWidth = 0;
    this.resizeObserver = new ResizeObserver(() => {
      const width = Math.round(this.getBoundingClientRect().width);
      if (width === lastWidth) return;
      lastWidth = width;
      this.placeLegend();
      this.fitCode();
      this.steadyCaption();
    });
    this.resizeObserver.observe(this);
    void document.fonts?.ready.then(() => {
      this.fitCode();
      this.steadyCaption();
    });

    let dragging = false;
    divider.addEventListener('pointerdown', (event) => {
      if (event.button !== 0) return;
      dragging = true;
      divider.setPointerCapture(event.pointerId);
      this.classList.add('ap-resizing');
      event.preventDefault();
    });
    divider.addEventListener('pointermove', (event) => {
      if (!dragging) return;
      const box = this.getBoundingClientRect();
      const share = splitAt(box.left, box.width, event.clientX);
      if (share !== null) apply(share, false);
    });
    const release = (event: PointerEvent) => {
      if (!dragging) return;
      dragging = false;
      if (divider.hasPointerCapture(event.pointerId)) divider.releasePointerCapture(event.pointerId);
      this.classList.remove('ap-resizing');
      const share = clampSplit(divider.getAttribute('aria-valuenow'));
      if (share !== null) apply(share, true);
    };
    divider.addEventListener('pointerup', release);
    divider.addEventListener('pointercancel', release);
    divider.addEventListener('dblclick', () => apply(null, true));
    divider.addEventListener('keydown', (event) => {
      // The arrow keys step through the recording everywhere else; on the divider they move it.
      const move = event.key === 'ArrowLeft' ? SPLIT_STEP : event.key === 'ArrowRight' ? -SPLIT_STEP : 0;
      if (move === 0 && event.key !== 'Home' && event.key !== 'End' && event.key !== 'Enter') return;
      event.preventDefault();
      event.stopPropagation();
      if (event.key === 'Enter') apply(null, true);
      else apply(clampSplit(event.key === 'Home' ? SPLIT_MAX : event.key === 'End' ? SPLIT_MIN : current() + move), true);
    });
  }

  // -- loading ------------------------------------------------------------------------

  private async load(input: string, step: number): Promise<void> {
    this.pause();
    this.input = input;
    this.el.input.value = input;
    if (input === CUSTOM && this.custom) {
      this.show(this.custom, step);
      return;
    }
    this.el.message.textContent = 'Loading…';
    this.el.empty.hidden = true;
    this.el.message.hidden = false;
    try {
      const url = `${this.getAttribute('traces') ?? 'traces'}/${this.getAttribute('topic')}/${input}.json`;
      const response = await fetch(url);
      if (!response.ok) throw new Error(`${response.status} ${response.statusText}`);
      const bundle: Bundle = await response.json();
      if (this.input !== input) return; // a newer request won
      this.show(bundle, step);
      this.el.message.hidden = true;
    } catch (error) {
      this.el.message.textContent = `Could not load this trace (${(error as Error).message}).`;
    }
  }

  private show(bundle: Bundle, step: number): void {
    this.bundle = bundle;
    this.model = new Model(bundle.events);
    this.notes = new Score(bundle.events);
    this.said = null;
    this.allCaptions = null;
    const final = structuredClone(this.model.stateAt(this.model.length));
    this.ending = final;

    this.views = [];
    let frames: ReturnType<typeof treeFrames> | undefined;
    for (const id of final.order) {
      const structure = final.structures[id];
      if (structure.kind === 'array') {
        const titled = final.order.filter((other) => final.structures[other].kind === 'array').length > 1;
        // Named bars that share a crowded stage are drawn lower, so that they can be wider: a name has its bar's width.
        const shared = structure.labelled && final.order.filter((other) => final.structures[other].kind !== 'seq').length > 2;
        const has = (op: string) => bundle.events.some((event) => event.op === op && event.id === id);
        const lower = shared ? { tallest: Math.max(3, structure.items.length * 0.25), crowded: has('array.pointer') && has('array.range') } : {};
        this.views.push({ id, view: structure.layout === 'heap' ? new HeapView(structure, { titled }) : new ArrayView(structure, { titled, ...lower }) });
      }
      else if (structure.kind === 'graph') {
        // Two graphs on one stage (a graph and one derived from it) need their names to be told apart.
        const titled = final.order.filter((other) => final.structures[other].kind === 'graph').length > 1;
        this.views.push({ id, view: new GraphView(structure, { titled }) });
      }
      else if (structure.kind === 'grid') {
        // Queues and stacks live in the tray; anything else on the stage makes a table worth naming.
        const titled = final.order.filter((other) => other !== id && final.structures[other].kind !== 'seq').length > 0;
        this.views.push({ id, view: new GridView(structure, { titled, sample: sampleValues(structure, bundle.events), events: bundle.events }) });
      }
      else if (structure.kind === 'buckets') {
        const titled = final.order.filter((other) => final.structures[other].kind === 'buckets').length > 1;
        this.views.push({ id, view: new BucketsView(structure, { titled, words: bucketWords(bundle.events, id) }) });
      }
      else if (structure.kind === 'nodes') {
        const titled = final.order.filter((other) => final.structures[other].kind === 'nodes').length > 1;
        frames ??= treeFrames(bundle.events);
        this.views.push({ id, view: new NodesView(structure, { titled, frame: frames.get(id), longest: longestNames(bundle.events, id) }) });
      }
      else if (structure.kind === 'net') this.views.push({ id, view: new NetView(structure) });
      else if (structure.kind === 'plane') this.views.push({ id, view: new PlaneView(structure) });
      else if (structure.kind === 'plot') this.views.push({ id, view: new PlotView(structure) });
      else if (structure.kind === 'pegs') this.views.push({ id, view: new PegsView(structure) });
      else if (structure.kind === 'text' && structure.under === null) {
        // Texts that end up aligned under this one are drawn in its picture.
        const guests = final.order.map((other) => final.structures[other]).filter((other) => other.kind === 'text' && other.under === id);
        this.views.push({ id, view: new TextView(structure, guests as TextState[]) });
      }
    }
    this.stage.setViews(
      this.views.map((v) => v.view),
      this.views.map((v) => readableFor(final.structures[v.id].kind, v.view)),
      // A chart or a plane is a picture, but its ticks and labels are small print too.
      this.views.map((v) => (['plane', 'plot'].includes(final.structures[v.id].kind) ? 0.8 : undefined)),
    );
    this.tray = new Tray(this.el.tray, final, bundle.events.some((e) => e.op === 'call'));
    this.buildLegend(bundle.events);
    this.stage.layout();
    this.markInstrumentation(bundle);

    this.longest = longestCaptions(bundle.events);
    this.steadyCaption();

    this.el.scrub.max = String(this.model.length);
    this.step = -1;
    this.goTo(step, true);
  }

  /**
   * On a narrow screen most captions take two lines and some three or more. The caption keeps the
   * height of the tallest one of the run, so that the buttons under it stay where the finger is.
   */
  private steadyCaption(): void {
    const box = this.el?.caption.parentElement;
    if (!box) return;
    box.style.minHeight = '';
    if (!this.longest.length || !window.matchMedia('(max-width: 960px)').matches) return;
    const probe = box.cloneNode(true) as HTMLElement;
    probe.classList.add('ap-probe');
    const [number, text] = [probe.querySelector('.ap-stepno')!, probe.querySelector('.ap-text')!];
    text.removeAttribute('aria-live');
    number.textContent = `${this.model?.length ?? 0} / ${this.model?.length ?? 0}`;
    // Out of the flow the copy would take the page's width: it has to wrap where the caption does.
    probe.style.width = `${box.getBoundingClientRect().width}px`;
    box.after(probe);
    let tallest = 0;
    for (const caption of [OPENING, ...this.longest]) {
      text.textContent = caption;
      tallest = Math.max(tallest, probe.offsetHeight);
    }
    probe.remove();
    box.style.minHeight = `${tallest}px`;
  }

  private buildLegend(events: TraceEvent[]): void {
    const used = new Set<string>();
    const names: Record<string, string> = { ...STATE_NAMES };
    const renamed = new Set<string>();
    for (const e of events) {
      if (e.op !== 'legend') continue;
      names[e.state] = String(e.name);
      renamed.add(e.state);
    }
    // A line drawn on the plane borrows a state's colour only to tell it from other lines, unless
    // the topic has named that state, which says the colour carries a meaning worth a key.
    for (const e of events) {
      if (typeof e.state !== 'string' || e.op === 'legend') continue;
      if (e.op !== 'plane.path' || renamed.has(e.state)) used.add(e.state);
    }
    const theme = currentTheme();
    this.el.legend.replaceChildren(
      // States the topic named come first, in the order it named them; the rest follow in the usual order.
      ...[...renamed, ...Object.keys(STATE_NAMES).filter((s) => !renamed.has(s))].filter((s) => used.has(s)).map((s) => {
        const chip = document.createElement('span');
        chip.className = 'ap-legend-item';
        chip.style.setProperty('--c', theme.states[s]);
        chip.textContent = names[s];
        return chip;
      }),
    );
  }

  private markInstrumentation(bundle: Bundle): void {
    for (const [lang, source] of this.sources) {
      const lines = Array.from(source.querySelectorAll<HTMLElement>('.line'));
      const edited = bundle.source !== undefined && bundle.source !== this.original(lang);
      const numbers = edited ? [] : bundle.lines[lang] ?? [];
      const real = new Set<number>();
      const seen = new Set<number>();
      numbers.forEach((line, k) => {
        seen.add(line);
        if (!ANNOTATIONS.has(bundle.events[k].op)) real.add(line);
      });
      lines.forEach((element, k) => element.classList.toggle('ap-instr', seen.has(k + 1) && !real.has(k + 1)));
    }
  }

  // -- playback -----------------------------------------------------------------------

  /** True for a player without a code panel that is driven by its page, as in compare mode. */
  private get compact(): boolean {
    return this.hasAttribute('compact');
  }

  /** The input of the run on screen, as data, so that a page can offer it for editing. */
  get data(): unknown {
    return this.bundle?.data;
  }

  /**
   * Show a recording made in the browser, from the reader's own input or from code the reader
   * edited. It joins the list of inputs under `name`. If it cannot be drawn, what was on the stage
   * comes back and the error is thrown with a message fit for the reader.
   */
  showCustom(bundle: Bundle, name = 'Your own input', atEnd = false): void {
    this.pause();
    const before = { bundle: this.bundle, step: this.step };
    try {
      this.show(bundle, atEnd ? bundle.events.length : 0);
      this.stage.render(0, Infinity);
    } catch (error) {
      if (before.bundle) this.show(before.bundle, Math.max(0, before.step));
      throw new Error(`the player has no picture for it (${(error as Error).message})`);
    }
    this.custom = bundle;
    let option = Array.from(this.el.input.options).find((o) => o.value === CUSTOM);
    if (!option) this.el.input.add((option = new Option(name, CUSTOM)));
    option.text = name;
    this.input = CUSTOM;
    this.el.input.value = CUSTOM;
    this.el.message.hidden = true;
    this.writeHash();
  }

  // -- editing the source -------------------------------------------------------------

  /** Whether this player offers to edit the source in a language and run the reader's version. */
  private editable(lang: Lang): lang is EditLang {
    return this.hasAttribute('editable') && EDITED.has(lang) && this.sources.has(lang) && !this.compact;
  }

  private readonly originals = new Map<Lang, string>();

  /** The source in a language as the page shows it: the text a reader starts editing from. */
  private original(lang: Lang): string {
    let text = this.originals.get(lang);
    if (text === undefined) {
      text = `${Array.from(this.sources.get(lang)?.querySelectorAll('.line') ?? [], (line) => line.textContent ?? '').join('\n')}\n`;
      this.originals.set(lang, text);
    }
    return text;
  }

  /** Open or close the editor of the language on show. The editor's code is loaded the first time it is asked for. */
  private async toggleEditor(): Promise<void> {
    const lang = this.language;
    if (!this.editable(lang)) return;
    if (!this.editors.has(lang)) {
      this.el.edit.disabled = true;
      try {
        const { openEditor } = await import('./editor');
        const traces = new URL(`${this.getAttribute('traces') ?? 'traces'}/`, location.href);
        const editor = openEditor({
          topic: this.getAttribute('topic') ?? '',
          language: lang,
          base: new URL('../', traces).href,
          original: this.original(lang),
          // The suggested changes are written for the Python.
          experiments: lang === 'python' ? JSON.parse(this.getAttribute('experiments') ?? '[]') : [],
          data: () => this.bundle?.data,
          show: (bundle, atEnd) => this.showCustom(bundle, 'Your edited code', atEnd),
        });
        this.editors.set(lang, editor);
        this.el.code.append(editor.element);
      } catch {
        this.el.edit.textContent = 'The editor could not be loaded';
        return;
      } finally {
        this.el.edit.disabled = false;
      }
    }
    if (!this.editing.delete(lang)) this.editing.add(lang);
    // The reader may have turned to another language while the editor loaded.
    this.setLang(this.language);
    if (this.editing.has(lang) && this.language === lang) this.editors.get(lang)?.focus();
  }

  /** Show one of the topic's inputs at a step, and wait until it is on the stage. */
  async open(input: string, step = 0): Promise<void> {
    if (this.broken) throw new Error(this.broken);
    await this.load(input, step);
  }

  /** A picture of the stage at a step, without the caption bar, and the caption that goes with it. */
  async capture(step: number): Promise<{ image: Blob; step: number; length: number; caption: string }> {
    if (!this.model) throw new Error('nothing is loaded');
    this.pause();
    this.goTo(step, true);
    // Enough pixels for print, whatever the size of the stage on the page.
    const scale = Math.max(2, 1400 / Math.max(1, this.el.stage.clientWidth));
    this.stage.setPixelRatio(Math.min(4, scale));
    const image = await snapshot({
      stage: this.el.stage,
      canvas: this.stage.renderer.domElement,
      render: () => this.stage.render(0, Infinity),
      theme: currentTheme().name,
      step: '',
      caption: '',
      bare: true,
      scale,
    }).finally(() => this.stage.setPixelRatio(null));
    return { image, step: this.step, length: this.model.length, caption: this.el.caption.textContent ?? '' };
  }

  /** Where the player is: for a page that shows several players and drives them together. */
  get progress(): { input: string; step: number; length: number; playing: boolean; lang: Lang } {
    return { input: this.input, step: Math.max(0, this.step), length: this.model?.length ?? 0, playing: this.playing, lang: this.language };
  }

  /** While both play, take each step together with `other`: this one keeps the time for both. */
  goInStepWith(other: AlgoPlayer): void {
    [this.partner, this.leads] = [other, true];
    [other.partner, other.leads] = [this, false];
  }

  /**
   * Go to a step, for a page that keeps the time itself. A short way forward is walked step by
   * step, so that it is drawn moving; any other move is a jump.
   */
  seek(step: number): void {
    if (!this.model) return;
    this.pause();
    const to = Math.max(0, Math.min(this.model.length, step));
    if (to > this.step && to - this.step <= 24) while (this.step < to) this.goTo(this.step + 1);
    else this.goTo(to, true);
  }

  /** Stop drawing while the player is out of sight, and start again when it is back. */
  rest(on: boolean): void {
    cancelAnimationFrame(this.frameHandle);
    if (!on && this.stage) this.frameHandle = requestAnimationFrame(this.frame);
  }

  /** How long the step ahead stays on screen, or 0 at the end. */
  private get ahead(): number {
    const next = this.model?.events[this.step];
    return next ? DURATIONS[next.op] ?? DEFAULT_DURATION : 0;
  }

  setSpeed(speed: number): void {
    if (!SPEEDS.includes(speed)) return;
    this.speed = speed;
    this.el.speed.value = String(speed);
    this.writeHash();
  }

  private announce(): void {
    this.dispatchEvent(new CustomEvent('ap-progress', { detail: this.progress, bubbles: true }));
  }

  /** Carry out a transport command by name: start, back, forward, end, play (toggle), resume, pause, theme, full. */
  command(name: string): void {
    if (name === 'edit') {
      void this.toggleEditor();
      return;
    }
    // A browser lets a page make sound only from a press of a button or a key, which every command is.
    this.speaker?.wake();
    if (name === 'sound') {
      this.setSound(!this.speaker);
      return;
    }
    if (name === 'invariant') {
      this.setWatching(!this.watching);
      return;
    }
    if (name === 'narrate') {
      this.setNarration(!this.narrator);
      return;
    }
    if (!this.model) return;
    switch (name) {
      case 'resume': if (!this.playing && this.step < this.model.length) this.play(); break;
      case 'pause': this.pause(); break;
      case 'start': this.pause(); this.goTo(0, true); break;
      case 'back': this.pause(); this.goTo(this.step - 1); break;
      case 'forward': this.pause(); this.advance(); break;
      case 'quiz': this.setQuiz(!this.quizzing); break;
      case 'end': this.pause(); this.goTo(this.model.length, true); break;
      case 'play': this.playing ? this.pause() : this.play(); break;
      case 'theme': {
        const next = document.documentElement.dataset.theme === 'projector' ? 'stage' : 'projector';
        document.documentElement.dataset.theme = next;
        localStorage.setItem('algoviz.theme', next);
        if (this.bundle) this.buildLegend(this.bundle.events);
        break;
      }
      case 'film':
        void this.openFilm();
        break;
      case 'snap':
        void this.saveImage();
        break;
      case 'full':
        this.toggleFull();
        break;
    }
  }

  // -- sound and voice ------------------------------------------------------------------

  /**
   * Go where another player is, for a page that follows a lecture: a step next to this one is
   * animated as if it had been taken here, and anything further is jumped to.
   */
  follow(to: { input?: string; step: number; lang?: Lang }): void {
    if (to.lang && to.lang !== this.language && this.sources.has(to.lang)) this.setLang(to.lang);
    if (to.input && to.input !== this.input && this.input !== CUSTOM) {
      if (Array.from(this.el.input.options).some((option) => option.value === to.input)) void this.load(to.input, to.step);
      return;
    }
    this.pause();
    this.goTo(to.step);
  }

  /** Whether each step is played as a note. Also for a page that drives several players. */
  setSound(on: boolean, pressed = true): void {
    if (on === !!this.speaker) return;
    if (on) {
      if (!Speaker.possible) return;
      this.speaker = new Speaker();
      if (pressed) this.speaker.wake();
    } else {
      this.speaker?.close();
      this.speaker = null;
    }
    if (!this.compact) sessionStorage.setItem(SOUND_KEY, on ? '1' : '0');
    this.querySelector('[data-do="sound"]')?.setAttribute('aria-pressed', String(on));
  }

  get sound(): boolean {
    return !!this.speaker;
  }

  /** Whether the topic's invariants are shown and checked at every step. */
  private setWatching(on: boolean): void {
    if (on === this.watching || this.rules.length === 0) return;
    this.watching = on;
    if (!this.compact) localStorage.setItem(WATCH_KEY, on ? '1' : '0');
    this.querySelector('[data-do="invariant"]')?.setAttribute('aria-pressed', String(on));
    this.watch();
  }

  /**
   * Hold every rule against the step on stage: a line under the stretch of an array each covers, and
   * its sentence with a mark for whether it holds. Code a reader has edited is held to the same rules.
   */
  private watch(): void {
    const list = this.querySelector<HTMLElement>('.ap-invariants');
    if (!list) return;
    const model = this.model;
    const on = this.watching && !!model && !!this.state && !!this.ending;
    list.hidden = !on;
    const findings = on ? inspect(this.rules, this.state!, this.ending!, model!.eventAt(this.step)) : [];
    for (const { id, view } of this.views) {
      if (!(view instanceof ArrayView)) continue;
      view.invariant(findings.filter((f) => f.applies).flatMap((f) => f.spans.filter((span) => span.id === id).map((span) => ({ lo: span.lo, hi: span.hi, tone: tone(f) }))));
    }
    if (!on) return;
    // One line for each sentence: two rules may say the same of two stretches.
    const lines = new Map<string, Finding[]>();
    for (const finding of findings) lines.set(finding.rule.says, [...(lines.get(finding.rule.says) ?? []), finding]);
    const items = [...lines].map(([says, found]) => {
      const live = found.filter((f) => f.applies);
      const broken = live.find((f) => tone(f) === 'broken');
      const state = live.length === 0 ? 'waiting' : broken ? 'broken' : live.some((f) => tone(f) === 'between') ? 'between' : 'holds';
      const mark = { waiting: '·', holds: '✓', between: '…', broken: '✗' }[state];
      const word = { waiting: 'Not yet in play', holds: 'Holds', between: 'Being restored inside the loop', broken: 'Broken' }[state];
      const item = document.createElement('li');
      item.dataset.state = state;
      const sign = document.createElement('span');
      sign.className = 'ap-invariant-mark';
      sign.textContent = mark;
      sign.title = word;
      sign.setAttribute('aria-label', `${word}:`);
      item.append(sign, says);
      if (broken) {
        const why = document.createElement('em');
        why.textContent = ` Broken here: ${broken.broken}.`;
        item.append(why);
      }
      return item;
    });
    list.replaceChildren(...items);
  }

  /** Whether the captions are read aloud. `now` reads the caption on screen at once, to show that it works. */
  private setNarration(on: boolean, now = true): void {
    if (on === !!this.narrator) return;
    if (on) {
      if (!Narrator.possible) return;
      this.narrator = new Narrator();
      if (now && this.step >= 1 && this.el.caption.textContent) this.narrator.say(this.el.caption.textContent, this.speed);
    } else {
      this.narrator?.stop();
      this.narrator = null;
    }
    sessionStorage.setItem(VOICE_KEY, on ? '1' : '0');
    this.querySelector('[data-do="narrate"]')?.setAttribute('aria-pressed', String(on));
    // A screen reader and the voice would read the same caption over each other.
    this.el.caption.setAttribute('aria-live', on || this.playing ? 'off' : 'polite');
  }

  // -- lecture mode ---------------------------------------------------------------------

  /** Whether the player has the whole screen, or the whole window where a page may not take the screen. */
  private get filled(): boolean {
    return this.classList.contains('ap-full');
  }

  private setFilled(on: boolean): void {
    if (on === this.filled) return;
    this.classList.toggle('ap-full', on);
    // The page behind must not scroll in the player's place.
    document.documentElement.classList.toggle('ap-behind', on);
    const button = this.querySelector<HTMLElement>('[data-do="full"]')!;
    button.setAttribute('aria-pressed', String(on));
    button.title = on ? 'Leave lecture mode (F)' : 'Lecture mode: full screen (F)';
    this.fitCode();
    this.steadyCaption();
  }

  /** An iPhone lets only a video have the screen, and a frame needs leave for it: the player then fills the window. */
  private toggleFull(): void {
    if (document.fullscreenElement === this) void document.exitFullscreen();
    else if (this.filled) this.setFilled(false);
    else if (!this.requestFullscreen) this.setFilled(true);
    else this.requestFullscreen().catch(() => this.setFilled(true));
  }

  private readonly onFullscreen = (): void => this.setFilled(document.fullscreenElement === this);

  private play(): void {
    if (!this.model) return;
    if (this.step >= this.model.length) this.goTo(0, true);
    this.playing = true;
    this.elapsed = 0;
    this.el.play.innerHTML = icon('pause');
    // A screen reader cannot keep up with a caption a second: it hears the captions again once paused.
    this.el.caption.setAttribute('aria-live', 'off');
    this.announce();
  }

  private pause(): void {
    if (!this.playing) return;
    this.playing = false;
    this.el.play.innerHTML = icon('play');
    this.el.caption.setAttribute('aria-live', this.narrator ? 'off' : 'polite');
    this.describe();
    this.writeHash();
    this.announce();
  }

  /** Download the stage at this step as a PNG, named after the topic, input and step. */
  private async saveImage(): Promise<void> {
    if (!this.model || !this.bundle) return;
    const blob = await snapshot({
      stage: this.el.stage,
      canvas: this.stage.renderer.domElement,
      render: () => this.stage.render(0, 1),
      theme: currentTheme().name,
      step: `${this.step} / ${this.model.length}`,
      caption: this.el.caption.textContent ?? '',
    });
    const link = document.createElement('a');
    link.href = URL.createObjectURL(blob);
    link.download = `${this.bundle.topic.replace('/', '-')}-${this.input}-step-${this.step}.png`;
    document.body.appendChild(link);
    link.click();
    link.remove();
    window.setTimeout(() => URL.revokeObjectURL(link.href), 10000);
  }

  // -- a film of the run ---------------------------------------------------------------

  /** Open the dialog that saves steps of this run as a video. Its code is loaded when it is asked for. */
  private async openFilm(): Promise<void> {
    if (!this.model || !this.bundle || this.filming || this.querySelector('.ap-film')) return;
    this.pause();
    const model = this.model;
    const { openFilmDialog } = await import('./film');
    openFilmDialog({
      element: this,
      length: model.length,
      step: this.step,
      name: `${this.bundle.topic.replace('/', '-')}-${this.input}`,
      theme: currentTheme().name === 'projector' ? 'projector' : 'stage',
      seconds: (from, to, speed, paced) => {
        let total = 0;
        for (let k = from; k < to; k++) total += this.filmed(k, speed, paced);
        return total / 1000;
      },
      record: (options, made, progress, signal, recording) => this.record(options, made, progress, signal, recording),
    });
  }

  /** Every caption of the run, worked out the first time a film paced for a voice asks. */
  private allCaptions: string[] | null = null;

  /**
   * How long a film stays on step `k` before the next, in milliseconds. Paced for a voice, no step is
   * shorter than its caption takes to say (step 0 has only the opening line, which a film does not show).
   */
  private filmed(k: number, speed: number, paced: boolean): number {
    const model = this.model!;
    const drawn = (DURATIONS[model.events[k]?.op] ?? DEFAULT_DURATION) / speed;
    if (!paced || k < 1) return drawn;
    this.allCaptions ??= captions(model.events);
    return Math.max(drawn, sayingTime(this.allCaptions[k - 1] ?? ''));
  }

  /**
   * Draw steps `from`..`to` frame by frame and give the frames to `made.sink`. The stage is laid out
   * 1280 CSS pixels wide for every film, so the text has the same proportions at every size, and it
   * is drawn out of sight; the player comes back as it was when the film is done or stopped.
   */
  private async record(
    options: FilmOptions,
    made: { sink: Sink; width: number; height: number; fps: number; captions?: (lines: Caption[]) => void },
    progress: (done: number, total: number, frame: HTMLCanvasElement) => void,
    signal: AbortSignal,
    recording: (done: number, total: number) => void,
  ): Promise<Blob | null> {
    const model = this.model;
    if (!model || !this.bundle) return null;
    const { sink, fps } = made;
    const LAYOUT = 1280;
    const scale = made.width / LAYOUT;
    const before = { step: this.step, theme: document.documentElement.dataset.theme, style: this.el.stage.getAttribute('style') };
    const dress = (theme: string | undefined) => {
      if (theme === undefined) delete document.documentElement.dataset.theme;
      else document.documentElement.dataset.theme = theme;
      this.stage.setTheme(currentTheme());
      this.buildLegend(this.bundle!.events);
    };

    this.pause();
    if (this.quizzing) this.command('quiz');
    this.filming = true;
    try {
      dress(options.theme);
      this.el.stage.style.cssText =
        `position:fixed;left:0;top:0;width:${LAYOUT}px;height:${(LAYOUT * 9) / 16 - BAR}px;min-height:0;max-height:none;opacity:0;pointer-events:none;z-index:-1;`;
      this.placeLegend();
      this.stage.setPixelRatio(scale);
      const css = stageRules();
      const dt = 1 / fps;
      const rate = Math.max(1, Math.min(8, options.speed));
      // Half a second on the first step, and a little over a second on the last for it to settle and be read.
      const lead = Math.round(fps * 0.5);
      const tail = Math.round(fps * 1.2);
      let span = 0;
      for (let k = options.from; k < options.to; k++) span += this.filmed(k, options.speed, options.paced);
      const total = Math.ceil((span / 1000) * fps) + lead + tail;
      // What a film has beside its pictures: the notes of each step, and each caption with its times.
      const cues: { at: number; tones: Tone[] }[] = [];
      const lines: Caption[] = [];
      const turned = (): void => {
        const at = index / fps;
        const said = lines[lines.length - 1];
        if (said) said.to = at;
        const event = model.eventAt(this.step);
        if (!event) return;
        lines.push({ from: at, to: at, text: this.el.caption.textContent ?? '' });
        if (options.sound && this.notes) cues.push({ at, tones: this.notes.at(event, this.state) });
      };

      let index = 0;
      const emit = async (): Promise<void> => {
        const frame = await picture({
          stage: this.el.stage,
          canvas: this.stage.renderer.domElement,
          render: () => this.stage.render(index === 0 ? 0 : dt, index === 0 ? Infinity : rate),
          theme: options.theme,
          step: `${this.step} / ${model.length}`,
          caption: this.el.caption.textContent ?? '',
          scale,
          css,
        });
        await sink.add(frame, index);
        index += 1;
        progress(index, Math.max(total, index), frame);
      };

      this.step = -1;
      this.goTo(options.from, true);
      turned();
      for (let k = 0; k < lead; k++) {
        if (signal.aborted) break;
        await emit();
      }
      let elapsed = 0;
      while (this.step < options.to && !signal.aborted) {
        elapsed += dt * 1000;
        for (let guard = 0; guard < 64 && this.step < options.to; guard++) {
          const duration = this.filmed(this.step, options.speed, options.paced);
          if (elapsed < duration) break;
          elapsed -= duration;
          this.goTo(this.step + 1);
          turned();
        }
        await emit();
      }
      for (let k = 0; k < tail && !signal.aborted; k++) await emit();
      if (signal.aborted) {
        sink.cancel();
        return null;
      }
      if (lines.length) lines[lines.length - 1].to = index / fps;
      made.captions?.(lines);
      if (options.sound && sink.sound) {
        const sound = await render(cues, index / fps, Math.max(1, Math.min(8, options.speed)));
        if (sound) await sink.sound(sound);
      }
      const film = await sink.finish(recording, signal);
      return signal.aborted ? null : film;
    } catch (error) {
      sink.cancel();
      throw error;
    } finally {
      if (before.style === null) this.el.stage.removeAttribute('style');
      else this.el.stage.setAttribute('style', before.style);
      dress(before.theme);
      this.stage.setPixelRatio(null);
      this.filming = false;
      this.placeLegend();
      this.step = -1;
      this.goTo(Math.max(0, before.step), true);
    }
  }

  /** Keep the picture in words beside the stage, for screen readers. With `aloud`, have it read out now. */
  private describe(aloud = false): void {
    if (!this.state) return;
    const text = spoken(this.state);
    this.el.spoken.textContent = text;
    if (aloud) {
      // Emptied first, so that asking twice at the same step is read twice.
      this.el.said.textContent = '';
      window.setTimeout(() => { this.el.said.textContent = text; }, 30);
    }
  }

  // -- predict the next step -----------------------------------------------------------

  private setQuiz(on: boolean): void {
    this.quizzing = on;
    this.el.quizToggle.setAttribute('aria-pressed', String(on));
    this.askFrom = this.step + 1;
    this.score = { right: 0, asked: 0 };
    if (!on) this.dismiss();
  }

  private dismiss(): void {
    this.asking = null;
    this.el.quiz.hidden = true;
  }

  /** Go one step forward, unless a prediction is due first. Returns false if it stopped to ask. */
  private advance(): boolean {
    if (!this.model) return false;
    if (this.asking) return false;
    if (this.quizzing && this.step >= this.askFrom && this.step < this.model.length) {
      const asked = question(this.model, this.step);
      if (asked) {
        this.ask(asked);
        return false;
      }
    }
    this.goTo(this.step + 1);
    return true;
  }

  private ask(asked: Question): void {
    this.resumeAfterAnswer = this.playing;
    this.pause();
    this.asking = asked;
    this.el.quizScore.textContent = this.score.asked ? `${this.score.right} of ${this.score.asked} right so far` : '';
    this.el.quizChoices.replaceChildren(
      ...asked.choices.map((text, k) => {
        const button = document.createElement('button');
        button.type = 'button';
        button.textContent = text;
        button.addEventListener('click', (event) => {
          event.stopPropagation();
          this.answer(k);
        });
        return button;
      }),
    );
    this.el.quiz.hidden = false;
    (this.el.quizChoices.firstElementChild as HTMLElement | null)?.focus({ preventScroll: true });
    // For a page that puts the question to a class as well (a live lecture).
    this.dispatchEvent(new CustomEvent('ap-question', { detail: { step: asked.step, choices: asked.choices }, bubbles: true }));
  }

  private answer(choice: number): void {
    const asked = this.asking;
    if (!asked || this.el.quiz.classList.contains('ap-answered')) return;
    const right = choice === asked.answer;
    this.dispatchEvent(new CustomEvent('ap-answer', { detail: { step: asked.step, answer: asked.answer }, bubbles: true }));
    this.score.asked++;
    if (right) this.score.right++;
    const buttons = Array.from(this.el.quizChoices.children) as HTMLElement[];
    buttons[asked.answer].classList.add('ap-right');
    if (!right) buttons[choice].classList.add('ap-wrong');
    this.el.quiz.classList.add('ap-answered');
    this.el.quizScore.textContent = `${right ? 'Right' : 'Not this time'} · ${this.score.right} of ${this.score.asked}`;
    // The page may keep the score, to ask about the topic again another day.
    this.dispatchEvent(new CustomEvent('ap-quiz', { detail: { ...this.score }, bubbles: true }));
    // Leave the answer on screen for a moment, then show the step itself.
    window.setTimeout(() => {
      this.el.quiz.classList.remove('ap-answered');
      if (this.asking !== asked) return;
      this.dismiss();
      this.askFrom = asked.step + GAP;
      this.goTo(asked.step + 1);
      if (this.resumeAfterAnswer) this.play();
    }, right ? 700 : 1600);
  }

  private goTo(step: number, snap = false): void {
    const model = this.model;
    if (!model) return;
    if (this.asking && step !== this.asking.step + 1) this.dismiss();
    step = Math.max(0, Math.min(model.length, Math.round(step)));
    if (step === this.step) return;
    const adjacent = Math.abs(step - this.step) === 1;
    const forward = step === this.step + 1;
    const before = step === this.step + 1 ? this.state : model.stateAt(step - 1);
    const state = model.stateAt(step);
    const event = model.eventAt(step);
    this.step = step;
    this.state = state;
    if (snap || !adjacent) this.snap = true;

    try {
      for (const { id, view } of this.views) {
        const structure = state.structures[id];
        view.group.visible = !!structure;
        if (structure) view.sync(structure, event, state);
      }
      this.sayEmpty(!this.views.some(({ id }) => state.structures[id]));
      this.tray?.update(state);
      if (this.watching) this.watch();
      if (this.input === CUSTOM) this.el.message.hidden = true;
    } catch (error) {
      // Only a recording made in the browser from a reader's code or input can do this: say so, and stop.
      if (this.input !== CUSTOM || step === 0) throw error;
      this.pause();
      this.el.message.textContent = `Step ${step} of this recording could not be drawn (${(error as Error).message}).`;
      this.el.message.hidden = false;
    }

    this.el.scrub.value = String(step);
    this.el.stepNo.textContent = `${step} / ${model.length}`;
    this.el.caption.textContent = event
      ? describe(event, before, state)
      : OPENING;
    this.el.scrub.setAttribute('aria-valuetext', `Step ${step} of ${model.length}`);
    if (this.filming) return;
    // A step taken forward is heard; a jump along the slider is not a step of the algorithm.
    if (forward && event && this.speaker && this.notes) this.speaker.play(this.notes.at(event, state), Math.max(1, this.speed));
    if (this.narrator && event && this.said !== step) this.narrator.say(this.el.caption.textContent ?? '', this.speed);
    this.said = step;
    this.highlightLine();
    if (!this.playing) this.describe();
    if (!this.playing) this.writeHash();
    this.announce();
  }

  /** Before anything is on the stage, say when something will be. */
  private sayEmpty(empty: boolean): void {
    this.el.empty.hidden = !empty;
    const model = this.model;
    if (!empty || !model) return;
    const ids = new Set(this.views.map(({ id }) => id));
    const first = model.events.findIndex((event) => event.op.endsWith('.new') && ids.has(String(event.id))) + 1;
    if (first <= this.step) this.el.empty.textContent = '';
    else if (this.step === 0) this.el.empty.textContent = first > 4 ? `Press play. The picture starts at step ${first}.` : 'Press play to start.';
    else this.el.empty.textContent = `The picture starts at step ${first}.`;
  }

  private readonly frame = (now: number): void => {
    this.frameHandle = requestAnimationFrame(this.frame);
    const dt = Math.min(0.1, (now - this.lastFrame) / 1000);
    this.lastFrame = now;
    if (this.filming) return;

    const together = this.partner?.playing ? this.partner : null;
    if (this.playing && this.model && !(together && !this.leads)) {
      this.elapsed += dt * 1000 * this.speed;
      for (let guard = 0; guard < 64; guard++) {
        if (this.step >= this.model.length) {
          this.pause();
          break;
        }
        // Two players in step take the time of the longer of their two steps.
        const duration = Math.max(this.ahead, together?.playing ? together.ahead : 0);
        if (this.elapsed < duration) break;
        // The voice sets the pace: the next step waits until this one's caption has been said.
        if (this.narrator?.busy) {
          this.elapsed = duration;
          break;
        }
        this.elapsed -= duration;
        if (together?.playing) {
          if (together.ahead) together.advance();
          else together.pause();
        }
        if (!this.advance()) break;
      }
    }

    const rate = this.snap || this.reducedMotion.matches ? Infinity : Math.max(1, Math.min(8, this.speed));
    this.snap = false;
    this.stage.render(dt, rate);
  };

  // -- code panel ---------------------------------------------------------------------

  private setLang(lang: Lang): void {
    if (!this.sources.has(lang)) return;
    this.language = lang;
    localStorage.setItem('algoviz.lang', lang);
    for (const [name, source] of this.sources) source.hidden = name !== lang || this.editing.has(name);
    for (const [name, editor] of this.editors) editor.element.hidden = name !== lang || !this.editing.has(name);
    const editing = this.editing.has(lang);
    this.classList.toggle('ap-editing', editing);
    this.el.edit.hidden = !this.editable(lang);
    this.el.edit.setAttribute('aria-pressed', String(editing));
    this.el.edit.textContent = editing ? 'Done editing' : 'Edit and run';
    this.el.edit.title = `Change the ${LANG_NAMES[lang]} code and watch your version run, here in the browser`;
    for (const tab of Array.from(this.el.tabs.children) as HTMLElement[]) {
      tab.setAttribute('aria-selected', String(tab.dataset.lang === lang));
    }
    this.highlightLine();
    this.fitCode();
    if (this.model) this.writeHash();
  }

  private highlightLine(): void {
    this.currentLine?.classList.remove('ap-current');
    this.currentLine = null;
    // While the reader is editing, the editor marks the line, in the text it holds.
    const inEditor = this.editing.has(this.language);
    for (const [name, editor] of this.editors) editor.follow(inEditor && name === this.language ? this.bundle : null, this.step);
    if (inEditor) return;
    // The lines of a run of edited code are lines of that code, not of the source shown here.
    if (this.bundle?.source !== undefined && this.bundle.source !== this.original(this.language)) return;
    const source = this.sources.get(this.language);
    const number = this.step >= 1 ? this.bundle?.lines[this.language]?.[this.step - 1] : undefined;
    if (!source || !number) return;
    const line = source.querySelectorAll<HTMLElement>('.line')[number - 1];
    if (!line) return;
    line.classList.add('ap-current');
    this.currentLine = line;
    // Keep the line in view without scrolling the page itself.
    const scroller = source;
    const top = line.offsetTop - scroller.offsetTop;
    const margin = scroller.clientHeight * 0.25;
    if (top < scroller.scrollTop + margin || top > scroller.scrollTop + scroller.clientHeight - margin) {
      scroller.scrollTop = top - scroller.clientHeight / 2;
    }
  }

  // -- deep links and keyboard --------------------------------------------------------

  private readHash(): { input?: string; step?: number; lang?: Lang; speed?: number } {
    const params = new URLSearchParams(location.hash.slice(1));
    const lang = params.get('lang') as Lang | null;
    return {
      input: params.get('input') ?? undefined,
      step: params.has('step') ? Number(params.get('step')) : undefined,
      lang: lang && LANGS.includes(lang) && this.sources.has(lang) ? lang : undefined,
      speed: params.has('speed') ? Number(params.get('speed')) : undefined,
    };
  }

  private writeHash(): void {
    if (this.compact) return;
    const params = new URLSearchParams({ input: this.input, step: String(this.step), lang: this.language });
    if (this.speed !== 1) params.set('speed', String(this.speed));
    history.replaceState(null, '', `#${params}`);
  }

  private readonly onHash = (): void => {
    const hash = this.readHash();
    if (hash.lang) this.setLang(hash.lang);
    if (hash.input && hash.input !== this.input) void this.load(hash.input, hash.step ?? 0);
    else if (hash.step !== undefined && hash.step !== this.step) this.goTo(hash.step, true);
  };

  private readonly onKey = (event: KeyboardEvent): void => {
    const target = event.target as HTMLElement;
    if (event.ctrlKey || event.metaKey || event.altKey) return;
    if (target.closest('input:not([type=range]), textarea, select, [contenteditable]')) return;
    const jump = event.shiftKey ? 10 : 1;
    // A key press is as good as a button for waking the sound (see `command`).
    this.speaker?.wake();
    switch (event.key) {
      case ' ': this.command('play'); break;
      case 'ArrowRight':
        this.pause();
        if (jump > 1) this.goTo(this.step + jump, true);
        else this.advance();
        break;
      case 'q': case 'Q': this.command('quiz'); break;
      case 'd': case 'D': this.describe(true); break;
      case 'm': case 'M': this.command('sound'); break;
      case 'n': case 'N': this.command('narrate'); break;
      case 'i': case 'I': this.command('invariant'); break;
      case 's': case 'S': this.command('snap'); break;
      case 'v': case 'V': this.command('film'); break;
      case 'ArrowLeft': this.pause(); this.goTo(this.step - jump, jump > 1); break;
      case 'Home': this.command('start'); break;
      case 'End': this.command('end'); break;
      case 'f': case 'F': this.command('full'); break;
      case 'Escape':
        // The browser leaves its own full screen by itself.
        if (!this.filled || document.fullscreenElement) return;
        this.setFilled(false);
        break;
      case 't': case 'T': this.command('theme'); break;
      case '1': case '2': case '3': case '4': case '5': case '6': case '7': case '8': {
        const lang = Array.from(this.sources.keys())[Number(event.key) - 1];
        if (lang) this.setLang(lang);
        break;
      }
      default: return;
    }
    event.preventDefault();
  };
}

if (!customElements.get('algo-player')) customElements.define('algo-player', AlgoPlayer);
