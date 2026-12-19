// The tray under the stage: call stack, queues and stacks, variables and counters.
// These are plain HTML, updated from the model's state at each step.

import { COUNTER_LABELS, type SeqState, type State } from './model';
import { nodeName } from './narrate';
import { formatNumber } from './plane';

interface Chip {
  key: string;
  text: string;
}

/** Make `container`'s children match `chips`, reusing elements so CSS can animate changes. */
function reconcile(container: HTMLElement, chips: Chip[], className: string): void {
  const existing = new Map<string, HTMLElement>();
  for (const child of Array.from(container.children) as HTMLElement[]) existing.set(child.dataset.key!, child);
  chips.forEach((chip, index) => {
    let element = existing.get(chip.key);
    if (element) {
      existing.delete(chip.key);
    } else {
      element = document.createElement('span');
      element.className = className;
      element.dataset.key = chip.key;
    }
    if (element.textContent !== chip.text) element.textContent = chip.text;
    if (container.children[index] !== element) container.insertBefore(element, container.children[index] ?? null);
  });
  for (const stale of existing.values()) stale.remove();
}

function panel(title: string, className: string): { root: HTMLElement; body: HTMLElement } {
  const root = document.createElement('section');
  root.className = `ap-panel ${className}`;
  const heading = document.createElement('h3');
  heading.textContent = title;
  const body = document.createElement('div');
  body.className = 'ap-panel-body';
  root.append(heading, body);
  return { root, body };
}

function valueText(state: State, seq: SeqState, value: number | string): string {
  return nodeName(state, seq.of, value);
}

const SEQ_HINTS: Record<string, string> = {
  queue: 'front → back',
  stack: 'bottom → top',
  priority: 'smallest first',
  list: '',
};

export class Tray {
  private readonly updaters: ((state: State) => void)[] = [];

  /** Build panels for everything the trace will ever show, so the layout never jumps. */
  constructor(root: HTMLElement, final: State, hasCalls: boolean) {
    root.replaceChildren();

    if (hasCalls) {
      const { root: element, body } = panel('Call stack', 'ap-panel-stack');
      const depth = document.createElement('span');
      depth.className = 'ap-hint';
      element.querySelector('h3')!.append(depth);
      root.append(element);
      this.updaters.push((state) => {
        const frames = state.stack.map((frame, depth) => ({
          key: String(depth) + ':' + frame.name + JSON.stringify(frame.args),
          text: `${frame.name}(${Object.entries(frame.args).map(([k, v]) => `${k}=${v}`).join(', ')})`,
        }));
        reconcile(body, frames, 'ap-frame');
        body.classList.toggle('ap-empty', frames.length === 0);
        depth.textContent = frames.length > 1 ? `${frames.length} deep` : '';
        // The newest call is drawn on top. Keep it in view however deep the stack gets.
        body.scrollTop = -body.scrollHeight;
      });
    }

    for (const id of final.order) {
      const structure = final.structures[id];
      if (structure.kind !== 'seq') continue;
      const { root: element, body } = panel(id, 'ap-panel-seq');
      element.dataset.kind = structure.seqKind;
      const hint = document.createElement('span');
      hint.className = 'ap-hint';
      hint.textContent = SEQ_HINTS[structure.seqKind] ?? '';
      element.querySelector('h3')!.append(hint);
      root.append(element);
      this.updaters.push((state) => {
        const seq = state.structures[id];
        const chips = seq?.kind === 'seq'
          ? seq.items.map((item) => ({
              key: String(item.key),
              text: valueText(state, seq, item.value) + (item.priority == null ? '' : ` · ${item.priority}`),
            }))
          : [];
        reconcile(body, chips, 'ap-chip');
        body.classList.toggle('ap-empty', chips.length === 0);
      });
    }

    if (final.vars.length > 0) {
      const { root: element, body } = panel('Variables', 'ap-panel-vars');
      root.append(element);
      this.updaters.push((state) => {
        reconcile(body, state.vars.map((v) => ({ key: v.name, text: `${v.name} = ${formatNumber(v.value)}` })), 'ap-var');
        body.classList.toggle('ap-empty', state.vars.length === 0);
      });
    }

    const names = Object.keys(COUNTER_LABELS).filter((name) => final.counters[name]);
    if (names.length > 0) {
      const { root: element, body } = panel('Operations', 'ap-panel-counters');
      root.append(element);
      const cells = names.map((name) => {
        const cell = document.createElement('div');
        cell.className = 'ap-counter';
        const number = document.createElement('strong');
        const caption = document.createElement('span');
        caption.textContent = COUNTER_LABELS[name];
        cell.append(number, caption);
        body.append(cell);
        return { name, number };
      });
      this.updaters.push((state) => {
        for (const { name, number } of cells) number.textContent = String(state.counters[name] ?? 0);
      });
    }
  }

  update(state: State): void {
    for (const update of this.updaters) update(state);
  }
}
