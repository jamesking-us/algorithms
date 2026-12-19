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
  /** Points in a plane that have no state or group. */
  point: string;
  /** Colours for numbered groups and for the series of a chart. */
  groups: string[];
  /** A scalar field, from its lowest value to its highest. */
  ramp: string[];
  /** A field that is a picture (see `rampKind`): shades of grey, dark to light. */
  picture: string[];
  /** A field that spans zero: negative, zero, positive. */
  diverging: string[];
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
  target: '#A98BFF',
  rejected: '#4a5060',
};

const GROUPS = ['#56B4E9', '#E69F00', '#009E73', '#CC79A7', '#F0E442', '#D55E00', '#0072B2'];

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
    point: '#f3f5fb',
    groups: GROUPS,
    ramp: ['#141d3a', '#22346a', '#2a5d96', '#2f8fa8', '#63c7b8'],
    picture: ['#0d1224', '#2c3349', '#5a6279', '#959db2', '#d2d7e2'],
    diverging: ['#f0a742', '#8c5a26', '#18203a', '#2a5d96', '#63b8ea'],
    // On the dark stage, visited is lifted to a lighter blue; tree is then an aqua, so the two are told apart at a glance.
    states: { ...STATES, visited: '#2f8fd6', tree: '#5fdfe6' },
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
    point: '#2b3350',
    groups: GROUPS,
    ramp: ['#f4f7fc', '#d6e2f3', '#a9c5e6', '#79a5d6', '#4d82bf'],
    picture: ['#1c2232', '#4a5163', '#7c8395', '#b5bbc7', '#eff1f5'],
    diverging: ['#d55e00', '#eeb27c', '#f4f6fa', '#8fbbe3', '#1f6fb5'],
    states: { ...STATES, frontier: '#d9c400', rejected: '#c3c8d2', target: '#7a5cd6', tree: '#17a2ab' },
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
  tree: 'In the tree',
  pivot: 'Pivot',
  target: 'Target',
  rejected: 'Ruled out',
};
