# TypeScript

The TypeScript tracer library, how a topic is written and registered, and what to watch for when
porting a topic from Python. Read [adding-a-topic.md](adding-a-topic.md) first: the rules there
(same traced operations in the same order, determinism, light instrumentation) apply unchanged.

## Layout and running

```
impl/typescript/
  package.json          "type": "module"; maps the import "#algoviz" to algoviz/index.ts
  tsconfig.json         type checking only (strict, erasable syntax only)
  algoviz/              the library: tracer.ts, prng.ts, fmath.ts, index.ts, topics.ts, runner.ts
  topics/<module>/<topic>.ts
  tests/tracer.test.ts  the library against spec/*.json
```

There is no build step. Node 22.18 or later runs `.ts` files directly by stripping the types, which
replaces each annotation with spaces, so line numbers in a stack trace are the source's own. The
code must therefore use only erasable TypeScript: no `enum`, no `namespace`, no constructor
parameter properties (`constructor(private x: number)`), no `import x = require()`. The type checker
enforces this (`erasableSyntaxOnly`). There are no runtime dependencies; TypeScript and the Node
type definitions are development dependencies, for the type check only.

```sh
cd impl/typescript && npm ci && npm test       # type check (tsc --noEmit) and the library's tests
python3 tools/algoviz.py check sorting/quicksort --langs typescript
python3 tools/algoviz.py fuzz sorting/quicksort --runs 100 --langs typescript   # Python always runs as the reference
```

`check` and `fuzz` run `node impl/typescript/algoviz/runner.ts <manifest>`, which reads the same
manifest as the other runners (topic id, input name, input path, output path, tab-separated) and
runs every job in one process.
Both take one optional filter, a substring of the topic id: `check sorting/` checks a whole
module, `check quick` every id containing `quick`.

The site also runs this code in the reader's browser, when they edit it (`web/player/src/ts-record.ts`),
so the library uses nothing that only Node has: `runner.ts` and `topics.ts` do the reading and writing.
A browser finds the line of a step in its own way, which it gives the library through the `line` of a
`Sink`. An index outside an array or a text throws a `RangeError`, which JavaScript itself would not do.

## A topic: one file, no registry

The topic `sorting/quicksort` is the file `impl/typescript/topics/sorting/quicksort.ts`: the path is
the id exactly, hyphens included (`graphs/breadth-first-search.ts`). The runner imports that file
and calls its exported `run(input, t)`; nothing else lists the topic. Adding a topic is adding that
file and its line in `sources` in the topic's `topic.json`:

```json
"typescript": "impl/typescript/topics/sorting/quicksort.ts"
```

`sources` lists the languages in the order python, cpp, csharp, java, typescript, go, rust, c.

```ts
// Quicksort with Lomuto partitioning (last element as pivot).
import type { TracedArray, Tracer } from '#algoviz';

function partition(a: TracedArray, lo: number, hi: number): number { ... }

export function run(input: { values: number[] }, t: Tracer): void {
  quicksort(t.array('a', input.values), t);
}
```

- Import everything from `'#algoviz'`. Types (`Tracer`, `TracedArray`, `GraphSpec`, ...) need
  `import type` or an inline `type` (`import { Prng, type Tracer } from '#algoviz'`); values that
  are used at run time (`Prng`, `fmath`) are imported normally.
- The input is the parsed JSON, typed by the topic: a small `interface Input` at the bottom next to
  `run`, using the library's `GraphSpec`, `GridSpec` and `PlaneSpec` for the standard shapes. JSON
  field names stay as they are (`input.max_rounds`); names in the code are camelCase.
- Keep the file's order and functions as in Python. A Python class becomes a TypeScript class; a
  Python tuple becomes a tuple type (`[number, number]`) or a small interface.
- Use single quotes, two-space indentation, `const` wherever possible, `===`. Helpers that the
  topic does not export stay unexported.

## The tracer API

The same operations as the other libraries, in camelCase. Optional arguments are trailing
parameters with defaults; `null` means "none" wherever Python takes `None`.

| Python | TypeScript |
|---|---|
| `t.array("a", values)`, `t.array("h", values, layout="heap")` | `t.array('a', values)`, `t.array('h', values, 'heap')` |
| `t.labelled_array("c", values, labels)` | `t.labelledArray('c', values, labels)` |
| `t.graph("g", spec, layout="layers")`, `t.empty_graph("g", True)` | `t.graph('g', spec, 'layers')`, `t.emptyGraph('g', true)` |
| `t.grid("m", spec)`, `t.table("dp", rows, cols)` | `t.grid('m', spec)`, `t.table('dp', rows, cols)` |
| `t.nodes("tree", "tree")`, `t.buckets("b", 8, labels)` | `t.nodes('tree', 'tree')`, `t.buckets('b', 8, labels)` |
| `t.plane("p", spec)`, `t.pegs("towers", names, 4)`, `t.text("s", "ABC")` | `t.plane('p', spec)`, `t.pegs('towers', names, 4)`, `t.text('s', 'ABC')` |
| `t.plot("c", series, "x", None, log_y=True, y_range=(0, 1), steps=["q"])` | `t.plot('c', series, 'x', null, { logY: true, yRange: [0, 1], steps: ['q'] })` |
| `t.net("n", [2, 3, 1], inputs, outputs)` | `t.net('n', [2, 3, 1], inputs, outputs)` |
| `t.queue("q", of="g")`, `t.stack("s")`, `t.priority_queue("pq")`, `t.list("order")` | `t.queue('q', 'g')`, `t.stack('s')`, `t.priorityQueue('pq')`, `t.list('order')` |
| `t.symbol_stack`, `t.symbol_queue`, `t.symbol_list`, `t.symbol_priority_queue` | `t.symbolStack`, `t.symbolQueue`, `t.symbolList`, `t.symbolPriorityQueue` |
| `t.enter("sort", lo=lo, hi=hi)`, `t.exit()` | `t.enter('sort', { lo, hi })`, `t.exit()` |
| `t.set("x", 7)`, `t.set("x", None)`, `t.note("...")`, `t.legend("done", "Alive")` | `t.set('x', 7)`, `t.set('x', null)`, `t.note('...')`, `t.legend('done', 'Alive')` |
| `t.pause()`, `t.resume()`, `Tracer.none()` | `t.pause()`, `t.resume()`, `Tracer.none()` |

Structures, where the name differs from Python's:

| Structure | TypeScript |
|---|---|
| Array | `size()` (also `length`), `get`, `set`, `less`, `swap`, `mark`, `range`, `pointer`, `extent`, `peek`, `toArray()` |
| Graph | `size()`, `label(u)`, `neighbors(u)` (a generator: `for (const v of g.neighbors(u))`), `inspect`, `weight(u, v)`, `edges()` (objects `{ u, v, weight }`), `directed`, `markNode`, `markEdge`, `setValue`, `setWeight`, `labelEdge(u, v, text \| null)`, `addNode(label, x?, y?)`, `addEdge(u, v, weight = 1)`, `removeEdge` |
| Grid | `rows()`, `cols()`, `size()`, `cell`, `row`, `col`, `isWall`, `neighbors(cell)` (a generator), `get`, `value`, `set`, `clear`, `setText`, `getReal`, `realValue`, `setReal`, `mark`, `setCell`, `markCell`, `addRow(label?)` |
| Node | `n.value` (a traced read), `n.value = 7` (a traced write), `n.peek()`, `n.next`, `n.next = m` (also `prev`, `left`, `right`, `parent`), `child(field)`, `setChild(field, m)`, `mark`, `note`, `key(i)`, `peekKey`, `keyCount`, `keys()`, `setKeys`, `childAt`, `childCount`, `children()`, `setChildren`, `colour`, and `n.id` |
| Nodes | `create(value, label?)`, `createKeys(keys)`, `free(n)`, `pointer(name, n \| null)`, `drop(name)` |
| Buckets | `count()`, `size(b)`, `probe`, `key(b, i)`, `peekKey`, `value`, `put(b, key, value?, label?)`, `setValue`, `remove`, `mark`, `resize` |
| Plane | `xMin()`, `xMax()`, `yMin()`, `yMax()`, `setField(cols, rows, f, relief = false, lo?, hi?)`, `add(x, y, label?, shape?)`, `x(p)`, `y(p)`, `move`, `remove`, `removeAll`, `mark`, `markAll`, `group(p, g \| null)`, `probe`, `pair`, `path(name, points, closed = false, state = null, fill = false)` with points as `[x, y]` pairs, `extend` |
| Plot | `add(series, x, y)`, `reference(name, y \| null)` |
| Net | `setWeights(layer, weights, biases)`, `activate`, `error`, `clear` |
| Text | `size()` (also `length`), `get`, `peek`, `toString()`, `equal(i, other, j)`, `align`, `append`, `splice`, `set`, `insert`, `remove(i, count = 1)`, `clear`, `mark`, `range`, `pointer` |
| Pegs | `count()`, `height(peg)`, `top(peg)`, `move(source, target)` |
| Queue, stack, list, priority queue | `push`/`pop`/`front` (queue), `push`/`pop`/`top` (stack), `append`/`get`/`toArray()` (list), `push(value, priority)`/`pop`/`minPriority()` (priority queue); all have `size()` and `empty()`. They are generic: `t.queue` holds numbers, `t.symbolQueue` strings. |

`Prng`: `new Prng(seed)` (a number or a bigint), `nextInt(bound)`, `nextDouble()`, `nextGaussian()`,
`shuffle(items)`, and `nextU64()`, which returns a `bigint`. `fmath`: `fmath.exp`, `log`, `sin`,
`cos`, `tanh`, `sigmoid` and `fmath.PI`.

## How values are written

- An event is one line of compact JSON: `{"op":...,<fields in call order>,"line":N}`. The `line` is
  the line of the nearest call outside `impl/typescript/algoviz/`, read from V8's stack trace; with
  `neighbors` it is the line of the `for` statement.
- Numbers: TypeScript has one number type, so an integer and a real that are equal are written
  the same way, `JSON.stringify` style: the shortest digits that read back as the same double,
  `1` for `1.0`, `1e-7`, `1e+21`; `-0` is written `0`. Python writes `1.0`, `1e-07` and `-0.0`, C++
  and C# use their own shortest forms and Java writes `1.0E-7`; the comparison reads every trace as
  numbers, so all of these agree. A `bigint` is written in full. `NaN` and `Infinity` are refused
  with an error, as Python's `allow_nan=False` does.
- Strings: `JSON.stringify`: `\"`, `\\`, `\n`, `\r`, `\t`, `\b`, `\f` and `\u00XX` for other control
  characters; everything else, `∞` and `→` included, as UTF-8.
- Keys of an object appear in insertion order, except that keys that look like array indices
  (`"0"`, `"12"`) come first in numeric order, as in every JavaScript object. Only `t.enter`'s
  arguments and `t.set` values can be objects, and key order does not matter to the comparison.

## Porting a topic from Python: the pitfalls

Most of these do not fail: the port runs and writes a trace whose numbers, or whose order of
events, quietly differ from Python's. The ones to check in every port are integers above 2^53,
the 32-bit bitwise operators, `//` and `%` on negative numbers, and ties in a minimum, a maximum
or a sort. `fuzz` finds them only if the generated inputs reach them.

**Integers.** A `number` is a double: integers are exact up to 2^53, so products of two
values below 2^26 are safe, but a hash that multiplies two 32-bit numbers, a modular product
`a * b % m` with `m` near 2^31, or any 64-bit arithmetic is not. Python's ints never overflow and
the C-family ports use 64-bit integers: wherever Python relies on that, compute in `bigint` (`BigInt(a) *
BigInt(b) % BigInt(m)`, then `Number(...)`), or split the product. `2 ** 53` and above silently loses
the last bits; check intermediate values, not just results.

**Bitwise operators work on 32 bits.** `x | 0`, `x & mask`, `x << k`, `x >> k` and `~x` first
truncate to a signed 32-bit integer: `2 ** 31 | 0` is negative and `x << 32` is `x`. Use `>>> 0`
to read a result as unsigned. For masks wider than 31 bits, or shifts of values that may exceed
2^31, use `bigint` or arithmetic (`Math.floor(x / 2)`). Python's `x >> 1` of a negative number
floors; JavaScript's `>>` does too, but only within 32 bits.

**Division and remainder.** `/` always gives a real: Python's `a // b` is `Math.floor(a / b)` and
`int(a / b)` is `Math.trunc(a / b)`. `%` takes the sign of the dividend, as in C: `-7 % 3` is `-1`
where Python gives `2`. Python's `divmod` and `%` on negative numbers need
`((a % b) + b) % b`. The ports in C++, C# and Java already take care of these; follow them.

**Rounding.** `Math.round` rounds halves up (`Math.round(2.5)` is 3, `Math.round(-2.5)` is -2);
Python's `round` rounds halves to even. `x.toFixed(2)` rounds exact ties away from zero, Python's
`f"{x:.2f}"` to even. Topics that need a number in a string write it out by hand (as
`simplex-method`'s `decimal` does): port that function, do not reach for `toFixed`.

**Numbers in strings.** `${x}` of a real gives `1` where Python's `str(1.0)` gives `1.0`, and
`0.00001` where Python gives `1e-05`. Integers are fine. Port the topic's own formatting code, as
for rounding.

**Floating point.** JavaScript computes every operation in IEEE 754 doubles, in the order written,
and never fuses a multiply and an add, so the same expression gives the same bits as Python. Keep
the grouping exactly: `a * b / c` is `(a * b) / c` in both, `x - k * hi - k * lo` is
`(x - k * hi) - k * lo`. `Math.sqrt`, `Math.floor`, `Math.abs`, `Math.min` and `Math.max` are exact;
`Math.exp`, `Math.log`, `Math.sin`, `Math.pow`, `**` on reals, `Math.hypot` and `Math.atan2` are not
the same everywhere: use `fmath`, or what the Python does (squared distances, cross products).
`Math.min(a, b)` with a `NaN` gives `NaN`, Python's `min` does not, but traces have no `NaN`.

**Prng.** Draw in the same order as Python, one call per statement. `prng.nextInt(n)` takes a
`number`; the state is a `bigint` inside, so a seed above 2^53 must be passed as a `bigint` (input
seeds are small). `shuffle` shuffles a plain array in place.

**Sorting.** `array.sort()` with no comparator sorts as strings (`[10, 9].sort()` is `[10, 9]`):
always pass one, `(a, b) => a - b`. `Array.prototype.sort` is stable, like Python's `sorted`; give
it the same key, and for tuples compare field by field (`a[0] - b[0] || a[1] - b[1]`). Strings
compare by UTF-16 code unit with `<`, which for ASCII is Python's order; do not use
`localeCompare`, and never subtract strings in a comparator: `(a, b) => a - b` on strings gives
`NaN` and leaves the array silently unsorted. Write `(a, b) => (a < b ? -1 : a > b ? 1 : 0)`.

**Ties in a minimum or maximum.** Python's `min` and `max`, with or without `key=`, return the
first of several equal extremes. Port them as a loop that replaces the best only on a strict
improvement (`<` for a minimum, `>` for a maximum); `<=` picks the last one and changes the trace.
A sort key such as `key=lambda k: (-score(k), k)` becomes an explicit comparator on both parts.

**Collections.** `Map` and `Set` iterate in insertion order, as Python's `dict` does. A Python `set`
has no such order, so traced code never iterates over one unsorted; where the Python sorts a set
before using it, sort the same way. A plain object as a map puts
integer-like keys first in numeric order: use `Map` for anything keyed by numbers or by arbitrary
strings. Tuples are not values in a `Map` or `Set` (`[1, 2] !== [1, 2]`): key by a string such as
`` `${r},${c}` `` or by a number such as `r * cols + c`. `list.index(x)` is `indexOf`, `x in list`
is `includes`, `list.remove(x)` is `splice(indexOf(x), 1)`, `list.pop(0)` is `shift()`,
`list.insert(i, x)` is `splice(i, 0, x)`, `a[-1]` is `a[a.length - 1]` (or `a.at(-1)!`).

**Strings.** Strings are UTF-16: `s.length` and `s[i]` count code units, so a character outside the
Basic Multilingual Plane counts twice; `[...s]` splits by code point as Python's `list(s)` does.
Traced texts are ASCII, so this matters only for labels such as emoji. `str * n` is
`s.repeat(n)`; `"".join(xs)` is `xs.join('')`; Python slices `s[a:b]` are `s.slice(a, b)`.

**Truthiness.** `0`, `''`, `null`, `undefined` and `NaN` are falsy in both languages, but an empty
array is truthy in JavaScript: `if (items)` is `if (items.length > 0)`. Write comparisons out.
Python's `x or default` is `x || default` only where `x` can never be `0` or `''` on purpose; for
"or the default when missing" use `??`.

**Iteration.** Python's `for i in range(n)` is `for (let i = 0; i < n; i++)`; `enumerate(xs)` is
`xs.forEach((x, i) => ...)` or `for (const [i, x] of xs.entries())`; `zip` has no built-in, index
both. Generators (`yield`) port to `function*`; `neighbors` is one, so the inspection event is
recorded when the loop takes the next neighbour, as in Python.

**Optional values.** Python's `None` is `null` (never `undefined`) in everything that is traced.
A missing JSON field reads as `undefined`: write `input.labels ?? null`.

**Exceptions.** `raise ValueError(...)` is `throw new Error(...)`. A topic that raises on bad input
must raise in the same cases.

## Porting notes

Smaller points found while porting the catalogue, by theme. Like the pitfalls above, most of those
under numbers, collections and strings change a trace without any error.

### Numbers and bits

- 32-bit hashes: a product such as `h * 0x85EBCA6B` or FNV's `h * 16777619` can pass 2^53 before
  the mask is applied, so `(h * C) & 0xFFFFFFFF` loses bits. Multiply with `Math.imul` and read the
  result as unsigned with `>>> 0`; fold with `>>>`, never `>>`, which sign-extends above 2^31:

  ```ts
  h = Math.imul(h, 0x85ebca6b) >>> 0;   // Python: h = (h * 0x85EBCA6B) & 0xFFFFFFFF
  h = (h ^ (h >>> 16)) >>> 0;           // Python: h ^= h >> 16
  ```

  A small multiplier is safe without `Math.imul`: `(h * 31 + c) & 0x7FFFFFFF` stays below 2^53 while
  `h` is below 2^31.
- Products pass 2^53 sooner than expected: two numbers below 10^8 (Karatsuba), an in-circle
  determinant (products of four coordinates), `a * b % m` with `m` near 2^31
  (modular exponentiation, Miller-Rabin, RSA, Pollard's rho, LCGs). Compute these in `bigint`,
  with a small `mulMod` helper for the modular case; compare with `0n` (`det > 0n`), and print with
  `String(x)`, which writes a `bigint` in full.
- Python's `%` on a negative left operand: `-len(xs) % w` is `(w - xs.length % w) % w`.
- `int(x)` truncates: `int(x + 0.5)` is `Math.trunc(x + 0.5)`, which differs from `Math.floor`
  when `x + 0.5` is negative.
- Fixed point: `(x * k) >> 16` overflows the 32-bit shift once `x * k` reaches 2^31; write
  `Math.floor((x * k) / 65536)`.
- Bit counting: `n.bit_length()` is `32 - Math.clz32(n)`, the index of the lowest set bit
  (`(w & -w).bit_length() - 1`) is `31 - Math.clz32(w & -w)`, both for values below 2^32;
  `bin(m).count('1')` is a short popcount loop.
- Precedence: Python's `x & (x - 1) == 0` means `(x & (x - 1)) == 0`, but in JavaScript `===` binds
  tighter than `&`. Write the brackets: `(x & (x - 1)) === 0`.
- `max(xs, default=0)` is `xs.length > 0 ? Math.max(...xs) : 0`; `Math.max()` of nothing is
  `-Infinity`.

### Collections and equality

- `includes`, `indexOf` and `===` compare arrays by reference, Python's `in` and `==` by value:
  `[[1, 2]].includes([1, 2])` is `false`. Write a small helper (`samePath(a, b)`, or
  `xs.some((x) => same(x, y))`) for list membership and list equality.
- A JSON object used as a lookup table inherits `constructor`, `toString` and the like, so
  `table[key]` is not `undefined` for those keys. Use `new Map(Object.entries(obj))`.
- `for (const x of xs)` sees elements pushed during the loop, as Python's `for` does; where the
  Python iterates over a copy (`for x in list(xs)`), iterate over `[...xs]`.
- `d.pop(k)` is `d.get(k)` followed by `d.delete(k)` (check for `undefined` where the Python
  checks `k in d`); `dict(pairs)` is `new Map(pairs)`; `all(...)` and `any(...)` are `every` and
  `some`, which stop at the same element.
- Slices: `xs[:-1]` is `xs.slice(0, -1)` (negative ends behave as in Python, do not clamp),
  `xs[-2::-1]` is `xs.slice(0, -1).reverse()`, `del xs[i]` is `xs.splice(i, 1)`, `del xs[k:]` is
  `xs.splice(k)`.
- `sorted(set(s))` is `[...new Set(s)].sort(cmp)` with an explicit comparator;
  `sorted(range(n), key=cmp_to_key(f))` is `[...Array(n).keys()].sort(f)` (both stable).
- `TracedNode.children()` and `keys()` return copies and `setChildren` copies its argument, as in
  Python.

### Strings and characters

- `s.replace(a, b)` in Python replaces every occurrence; JavaScript's `replace` with a string
  replaces only the first. Use `replaceAll`.
- `s.split()` with no argument is `s.split(/\s+/).filter((w) => w !== '')`; `s.split(' ')` is the
  same in both languages.
- `s.capitalize()` also lower-cases the rest:
  `s.charAt(0).toUpperCase() + s.slice(1).toLowerCase()`.
- `head, _, tail = s.partition(' ')` is an `indexOf(' ')` and two slices, with an empty tail when
  there is no space.
- `chr(65 + p)` is `String.fromCharCode(65 + p)`. Where Python hashes or indexes characters with
  `ord` and the text may go beyond the BMP, work in code points: `for (const ch of text)` with
  `ch.codePointAt(0)!`, and keep a parser's input as `[...s]` so that positions match Python's.

### Traced calls

- Never spread a traced generator: `[...g.neighbors(u)]` records every inspection up front.
  Python's `enumerate(g.neighbors(u))` is a `for...of` with a counter.
- A traced read made only for its event stays: write it as `void node.value;`.
- Python keyword arguments become positional, with the skipped ones given their defaults:
  `plane.path(name, pts, state=s, fill=True)` is `plane.path(name, pts, false, s, true)`.
- A method passed as a function loses its `this`: `plane.set_field(..., forest.share)` is
  `plane.setField(..., (x, y) => forest.share(x, y))`.

### Control flow, classes and exceptions

- `next(... for r in ... for c in ...)` over a nested loop is a labelled `break`.
- A variable assigned inside `while (true)` and used after it is declared with `let` before the
  loop.
- A Python base class whose methods raise `NotImplementedError` is an `abstract class` with
  `protected abstract` methods. A subclass cannot touch `this` before `super()`: compute the value
  in a local first.
- An exception the topic catches itself is a small `class ... extends Error`; catch it with
  `instanceof` and rethrow anything else. A function that always throws returns `never`.
- Python names that are reserved words in JavaScript (`new`, `default`, `delete`, `function`,
  `var`, `this`, `switch`) must be renamed.

### The type check

- `noUnusedLocals` and `noUnusedParameters` are on (error TS6133). Drop an unused parameter (or
  prefix it with `_` where the signature is fixed), drop a `private` field that the Python stores
  but never reads, and drop a loop variable or bound that the port no longer needs.
- Mixed operation lists type well as `[string, ...number[]][]` or a union of tuple types; nested
  lists such as game trees as `type Tree = number | Tree[]`. Both avoid `!` and casts.
- An input field the Python tests with `"k" in input` is optional in the `Input` interface
  (`k?: number`) and tested with `input.k !== undefined`.
- A traced structure created only in some cases is typed `TracedArray | null` and narrowed by
  testing the structure itself.

## Exemplars

Ported first, to prove the library: `sorting/quicksort`, `graphs/breadth-first-search`,
`dynamic-programming/edit-distance` (a table), `trees/binary-search-tree` (linked nodes),
`machine-learning/k-means` (plane, Prng), `optimization/simulated-annealing` (Prng, fmath, plot),
`machine-learning/multilayer-perceptron` (net, reals, pause), `strings/lr-parsing` (symbol stacks,
text tables, classes), `systems/generational-gc` (a growing graph, string queues and lists) and
`systems/power-of-two-choices` (labelled arrays, plot references and steps). Each matches its
golden traces and Python on 100 fuzzed inputs.
