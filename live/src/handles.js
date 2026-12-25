// Names for the leaderboards. A reader never types one, so nobody's real name, and nothing rude, can
// end up on a public board. Every first word is kind, and no second word is unkind after it: keep it so
// when adding to the lists.

const KIND = [
  'Able', 'Agile', 'Amber', 'Autumn', 'Bold', 'Brave', 'Bright', 'Brisk', 'Calm', 'Careful', 'Cheerful', 'Clever',
  'Coral', 'Cosmic', 'Curious', 'Daring', 'Eager', 'Earnest', 'Elegant', 'Fearless', 'Friendly', 'Gallant', 'Gentle', 'Glad',
  'Golden', 'Graceful', 'Happy', 'Helpful', 'Honest', 'Hopeful', 'Humble', 'Inventive', 'Jolly', 'Keen', 'Kind', 'Lively',
  'Lucky', 'Lunar', 'Merry', 'Mindful', 'Nimble', 'Noble', 'Patient', 'Playful', 'Polite', 'Proud', 'Quick', 'Quiet',
  'Radiant', 'Ready', 'Silver', 'Sincere', 'Solar', 'Spring', 'Steady', 'Sunny', 'Swift', 'Thoughtful', 'Tidy', 'Trusty',
  'Upbeat', 'Valiant', 'Vivid', 'Wise',
];

const THINGS = [
  'Array', 'Beacon', 'Branch', 'Bridge', 'Buffer', 'Cache', 'Channel', 'Cipher', 'Circuit', 'Compass', 'Counter', 'Cursor',
  'Cycle', 'Deque', 'Digit', 'Edge', 'Filter', 'Forest', 'Graph', 'Grid', 'Heap', 'Index', 'Iterator', 'Kernel',
  'Lambda', 'Lattice', 'Ledger', 'List', 'Loop', 'Matrix', 'Mutex', 'Network', 'Node', 'Oracle', 'Parser', 'Path',
  'Pivot', 'Pixel', 'Pointer', 'Prefix', 'Prime', 'Proof', 'Queue', 'Record', 'Register', 'Router', 'Search', 'Segment',
  'Sequence', 'Signal', 'Sketch', 'Sorter', 'Stack', 'String', 'Table', 'Tensor', 'Thread', 'Token', 'Tree', 'Trie',
  'Tuple', 'Vector', 'Vertex', 'Window',
];

/** A handle such as "Patient Heap 4821": one of about 37 million. Whether it is taken is for the caller to see. */
export function handle() {
  const [a, b, c] = crypto.getRandomValues(new Uint32Array(3));
  return `${KIND[a % KIND.length]} ${THINGS[b % THINGS.length]} ${1000 + (c % 9000)}`;
}
