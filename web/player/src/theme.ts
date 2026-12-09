// The visual language: one colour per state, the same everywhere.
//
// Hues come from the Okabe-Ito palette, which stays distinguishable under the common forms
// of colour blindness. Two themes: "stage" for screens, "projector" for bright rooms.

export interface Theme {
  name: 'stage' | 'projector';
  background: string;
  backgroundEdge: string;
  grid: string;
  /** Unmarked elements: bars interpolate from idleLow to idleHigh by value. */
  idleLow: string;
  idleHigh: string;
  nodeFill: string;
  edge: string;
  /** Grid cells: open floor and walls. */
  cell: string;
  wall: string;
  states: Record<string, string>;
  /** Transient highlights for the event being shown. */
  focus: Record<string, string>;
  bloom: number;
}

const STATES = {
  active: '#E69F00',
  frontier: '#F0E442',
  visited: '#0072B2',
  done: '#009E73',
  path: '#D55E00',
  tree: '#56B4E9',
  pivot: '#CC79A7',
  target: '#CC79A7',
  rejected: '#4a5060',
};

const FOCUS = {
  compare: '#56B4E9',
  read: '#56B4E9',
  swap: '#D55E00',
  write: '#D55E00',
  inspect: '#ffffff',
};

export const THEMES: Record<Theme['name'], Theme> = {
  stage: {
    name: 'stage',
    background: '#0b1020',
    backgroundEdge: '#05070f',
    grid: '#1b2540',
    idleLow: '#3d4a6b',
    idleHigh: '#7d8db5',
    nodeFill: '#141c33',
    edge: '#34405f',
    cell: '#1a2440',
    wall: '#56648a',
    states: { ...STATES, visited: '#2f8fd6' },
    focus: FOCUS,
    bloom: 0.55,
  },
  projector: {
    name: 'projector',
    background: '#ffffff',
    backgroundEdge: '#eef1f6',
    grid: '#dfe4ee',
    idleLow: '#9aa6bf',
    idleHigh: '#5f6f91',
    nodeFill: '#ffffff',
    edge: '#9aa6bf',
    cell: '#e9edf5',
    wall: '#5f6f91',
    states: { ...STATES, frontier: '#d9c400', rejected: '#c3c8d2' },
    focus: { ...FOCUS, inspect: '#111111' },
    bloom: 0,
  },
};

/** Human-readable names for the legend. */
export const STATE_NAMES: Record<string, string> = {
  active: 'Being examined',
  frontier: 'Discovered',
  visited: 'Processed',
  done: 'Final',
  path: 'Answer',
  tree: 'Search tree',
  pivot: 'Pivot',
  target: 'Target',
  rejected: 'Ruled out',
};
