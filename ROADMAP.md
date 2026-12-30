# Roadmap: A Visual Guide to Algorithms and Data Structures

A teaching aid for college professors and senior engineers. Every commonly taught
algorithm and data structure is implemented in eight languages, **Python, C++, C#, Java,
TypeScript, Go, Rust and C**, and every implementation can be *watched* executing in a
high-quality, web-based rendering.

This document is the plan: what gets built, how it fits together, in what order, and
what has to be true before each phase is called done.

## Status

| Phase | State |
|---|---|
| 0. Foundations and vertical slice | **Done.** Trace format, four tracer libraries, conformance and fuzz tooling, player, site, CI. |
| 1. Platform and classic core | **Done.** Every Tier 1 topic of the first catalog (modules A to J) is in. Scenes: bars, heap tree, graph, grid and table, linked nodes (lists, binary trees, coloured nodes, nodes of several keys, express lanes), buckets, text, pegs. |
| 2. AI and optimization showcase | **Done.** Plane, chart and network scenes. Genetic algorithm, hill climbing, gradient descent, simulated annealing, particle swarm, two-opt, perceptron, multilayer perceptron, k-means, regression, k-nearest neighbours, and game search (minimax, alpha-beta, Monte Carlo tree search, value iteration, Q-learning, constraint satisfaction). |
| 3. The full standard curriculum | **Done.** Every Tier 2 topic of the first catalog is in. Compare mode (`/compare/`), the complexity lab (`/lab/`), predict-the-next-step prompts, course packs (`/courses/`) and catalog search are in. Any step can be saved as a PNG for slides. Not built: GIF / video export and LMS packaging (a topic can be embedded with an iframe of its page). |
| 4. Advanced topics and the long tail | **Done.** Every Tier 3 topic is in. Live execution in the browser (section 2.3) works for the Python implementations: every topic page can re-record a run from an edited input. The Python and the TypeScript can be edited and run too (phase 14); the other languages are not run in the browser. Offline use works: visited pages are kept, and the whole site can be saved from the "How it works" page. Screen readers get each step's caption and a description of the picture in words. Not built: localization. |
| 5. Extended catalog | **Done.** 212 more topics were added to the plan (section 6): more variants in every module, and two new modules, O (operating, memory and distributed systems) and P (simulation and procedural generation). All 393 topics are built, each in all four languages with identical traces, a lesson and property tests. They were written in batches of five to nine, each verified in all four languages before it was merged. Along the way the tracers gained changeable edge weights and edge labels, self-loops, renamable legend states, clearable and real-valued table cells with slanted long headings, named buckets, text that can be edited in place, a stack of symbols, titles for structures that share the stage, and negative values drawn below a zero line. |
| 6. Further extension | **Done.** 89 more topics were added to the plan (section 6), in every module: more data structures (van Emde Boas, wavelet and R-trees, heavy-light and centroid decomposition), graph algorithms (blossom matching, Bron-Kerbosch, Girvan-Newman), string and parsing algorithms (Ukkonen, Kasai, Earley), numerics, geometry and graphics, planning and learning, concurrency and distributed protocols (Peterson, readers-writers, MVCC, Paxos, Chandy-Lamport), and simulations (Gray-Scott, Schelling, SIR), for 482 in all. All 482 are built, each in all four languages with identical traces, a lesson and property tests, written in batches that were each verified in all four languages before they were merged. Along the way the tracers gained table cells that show short text such as ∞, tables that grow a row at a time, and a check that no two structures share an id; the player gained chart scales that zoom onto values bunched far from zero and compact tiny numbers in table cells. |
| 7. Language models and agents | **Done.** 42 more topics were added to the plan (section 6), most in two new modules: Q (language models and retrieval: tokenizers, sampling, constrained decoding, quantization, embeddings, vector indexes, hybrid search, retrieval-augmented generation, compaction, prompt caching) and R (AI agents: the agent loop and the workflow patterns built on it, task graphs, durable execution, edit formats, permission rules, evaluation metrics such as pass@k and time horizon, tracing, and safety checks such as the lethal trifecta). Each topic is real code in all four languages; where a topic needs a language model, a small scripted stand-in plays its part and the lesson says so, because the subject is the machinery around the model. All 524 are built, each in all four languages with identical traces, a lesson and property tests. The site gained a Concepts page that lists the vocabulary of the field, 116 terms, with the topics where each can be watched, and a course that puts the new topics in teaching order. The player now keeps the stage clear of the colour key. |
| 8. Inside the model, and the tools around agents | **Done.** 41 more topics were added to the plan (section 6): how a transformer generates (key-value cache, rotary positions, multi-head attention, speculative decoding, mixture-of-experts routing, watermarking, continuous batching), how models learn and are measured (reverse-mode autodiff, diffusion, contrastive learning, graph networks, superposition, activation patching, calibration, policy gradient, reward hacking, Thompson sampling, successive halving, Bayesian optimization), how agents are run reliably (tree of thoughts, memory, streamed tool arguments, circuit breakers, idempotency keys, sagas, work stealing, leases), and a new module S of developer tools that agents lean on (bisecting, delta debugging, three-way merge, text CRDTs, fuzzing, dataflow analysis, type inference, code search, Merkle sync, incremental builds). All 565 are built, each in all four languages with identical traces, a lesson and property tests. No topic calls a model: the transformer and agent topics run small scripted stand-ins and say so, and the learning topics really train at toy scale. The Concepts page grew to 130 terms and there is a fourth course, on the tools under a coding agent. |
| 9. Compilers, version control and reasoning | **Done.** 49 more topics were added to the plan (section 6): how compilers and analysers read code (SSA form, register allocation, abstract interpretation, symbolic execution, taint tracking, e-graphs, Datalog, LR parsing), how version control and builds work underneath (the Git object store, rebase, blame, content-defined chunking, dependency resolution, test impact selection, syntax-tree diff, operational transformation), reasoning and synthesis (clause-learning SAT, Prolog-style resolution, program synthesis, program repair, RRT planning, imitation learning, actor-critic, belief propagation), how models are trained and understood (sparse autoencoders, linear probes, double descent, residual connections, learning-rate schedules, adversarial examples, Shapley values, conformal prediction), evaluating and running agents (sequential testing, false discovery control, item response theory, contamination checks, Reflexion, hedged requests, semantic caches, snapshots), and classic gaps (hash array mapped trie, learned index, Hamming and Reed-Solomon codes, lock-free queue, branch predictor, Fourier epicycles, slime mould, ray tracing with a bounding-volume hierarchy). All 614 are built, each in all four languages with identical traces, a lesson and property tests. As before, no topic calls a model: agent and serving topics run scripted stand-ins and say so, and the training topics really compute at toy scale, with the limits of that scale stated in each lesson. Every new topic is placed in a course, the developer-tools course gained units on stored history, the compiler and reasoning about programs, and the Concepts page has 132 terms. |
| 10. A better player, then models, hardware and classics | **Done.** First the player: views that share the stage are sized so that tables and text beside a large graph stay readable, long text wraps, numbers print plainly, and the trace format gains graphs that grow and lay out in layers, charts with log axes, fixed ranges, steps and reference lines, filled paths and fixed colour scales on the plane, text in queues and stacks, and named array elements. Then 50 more topics (section 6): inside today's models (online softmax, paged KV cache, state-space models, preference learning, PPO clipping, pruning, model merging, integrated gradients, product quantization), measuring properly (ROC curves, cross-validation, active learning, streaming quantiles, heavy hitters, log template mining), agents and infrastructure (HTN planning, contract nets, voting rules, capability tokens, power of two choices, PID control, bin packing, Dyna-Q), systems and hardware (cache simulator, MESI coherence, Tomasulo, fair spinlocks and RCU, quorum replication, PBFT, generational GC, MapReduce), classics still missing (approximation and online algorithms, Karger's min cut, the alias method, Hamiltonian Monte Carlo, SVD, Knuth-Plass line breaking, seam carving, space-filling curves, Kahan summation), and images, games, compression and languages (edge detection, dithering, collision detection, crowd pathfinding, regret matching, asymmetric numeral systems, compressed posting lists, Pratt parsing, Shamir secret sharing). All 664 are built, each in all four languages with identical traces, a lesson and property tests. Stand-ins (a scripted labeller, a simulated room, a scheduled set of threads) are named as such in each lesson, and every trained or fitted number is computed by the code on screen. The new topics are placed in the courses, with new units on learning from preferences, inside the processor, and pictures and shapes. |
| 11. Eight languages | **Done.** TypeScript, Go, Rust and C joined Python, C++, C# and Java. Each new language got a tracer library that writes the same trace format, a runner, unit tests, CI jobs and a guide (`docs/lang-typescript.md`, `docs/lang-go.md`, `docs/lang-rust.md`, `docs/lang-c.md`); the site shows eight code tabs and keys 1 to 8 switch between them. Then all 664 topics were ported to all four, 2,656 new implementations, each checked against the golden traces and against the Python reference on randomly generated inputs before it was merged, in batches of about 45 topics with the whole catalog re-verified in all eight languages before each was published. The lessons learned while porting (where float constants, integer widths, `%` on negatives, ties and creation order make traces drift apart) are written up in each language guide, and `tools/new_topic.py` now scaffolds all eight. Every one of the 5,312 implementations produces the identical trace for each of the 2,472 golden inputs. |
| 12. Findable | **Done.** A sitemap (`/sitemap.xml`) lists every page a reader can land on, and `/robots.txt` points to it. Every page names its canonical address and carries the tags other sites read to preview a link: a title, a description and a picture. Each topic has its own picture, a card with its stage part of the way through its first input over its title (`web/scripts/cards.mjs`, `npm run cards`); the cards are kept between builds and drawn again only when the recording, the title or the player changes. Topic pages describe themselves to search engines as learning resources (schema.org). Embeds are marked noindex and point to their topic page. An address that is not a page gets a page that says so. |
| 13. Every animation looked at | **Done.** `npm run audit` (`web/scripts/audit.mjs`) opens every topic on a phone, a laptop and a desktop screen, stops at five points of the run and measures what is on the stage: text that leaves the stage or is cut off, labels that cover one another, text too small to read, an empty stage, a stage mostly unused, a caption or a key that does not fit, a page wider than its screen, errors in the console. `audit-report.mjs` turns the measurements into a ranked report with a picture of each finding. Between the first run and the last, the topics with no finding on any screen rose from 138 to 300 of 664; pictures with labels on top of one another fell from 262 to 123 on a phone, 74 to 53 on a laptop and 61 to 41 on a desktop; pictures with text under the readable size fell from 240 to 157, 326 to 187 and 205 to 42; a key covering the drawing (9 on a phone) and a page wider than its screen are gone, and no stage is empty or runs off its edge. A second round took the topics with no finding from 300 to 522 of 664. Pictures with labels on top of one another fell from 123 to 14 on a phone, 53 to 1 on a laptop and 41 to 0 on a desktop, and pictures with small text from 157 to 74, 187 to 16 and 42 to 10. What did most of it is shared code: a pass that looks at where the labels fall on the screen after each step and moves the ones that may move (names, notes, badges, weights) off the others (`declutter.ts`), views that grow into the room their neighbours leave, a taller stage on a phone when the picture is tall, and a smaller page heading on a laptop. What remains is mostly small print: tables of 25 columns and more on a phone, and trees with long names in their nodes. The fixes went into the shared drawing code, so every topic gets them: a taller stage where the screen has the room, the key above the stage on a phone, names beside points that step aside for one another, pointers and range names under an array that take a line each when they would meet, a larger least size for free-standing text on a stage with the width for it, axis ticks and titles that stay clear of the plot, badges that sit beside a node's name. A sample of the audit and a set of checks in a real browser (`npm run smoke`) run in CI after the build. |
| 14. Edit the code and watch it run | **Done.** The Python and TypeScript tabs of every topic have **Edit and run**: the code opens in an editor (CodeMirror, loaded only then), runs in the reader's browser, and the new recording plays on the stage like any other. The highlighted line follows the edited text. An error names its line, marks it and shows the steps recorded before it; a loop that never ends is stopped at 20,000 steps; a recording the player cannot draw is refused with the reason. Printed output appears under the editor. Python runs on the runtime the site already carries (Pyodide). TypeScript needs no runtime: its types are taken out, not checked, with every line left where it was, and it runs against the same tracer library as in `impl/typescript`; a test runs all 664 topics this way and compares each with its golden traces. Edits are kept per topic and language in the browser, with **Reset to original**; the other language tabs keep showing the original. On the Python tab 34 flagship topics list **things to try** (`catalog/experiments.json`), 62 small changes with what to look for, each applied by a button and each proved by a test to change the recording as described. |
| 15. Tools for lecturers | **Done.** **Lectures:** *Add this step to my lecture* under any player collects stops, each a topic at an input, a step and a language, with a note; `/lecture/` reorders them, presents them in full screen with the keys of a presenter remote, and puts the whole lecture in its link, so nothing is stored on a server. Every course and every unit of a course can be presented the same way. **Handouts:** `/handout/` makes a page for print or PDF from any topic: the idea, the costs, six frames of the run (each can be moved to another step) and the code in a chosen language. **Video:** the film button (key `V`) saves a run, or a range of its steps, as an MP4 drawn frame by frame at a chosen speed and size in dark or light colours (WebCodecs and `mp4-muxer`), or as a GIF for a short clip; a browser without a video encoder draws the frames first and then records them playing. Checked in Chromium and Firefox. Everything is made in the browser. |
| 16. Seeing more in a run | **Done.** **Invariants:** `catalog/invariants.json` states what stays true while a topic runs; the player checks each rule against the picture at every step (**I**), underlines the stretch of an array it covers, and says where code a reader has edited breaks it. A test holds every rule against every recording. **Sound and voice:** each step can be heard as a note, higher for a larger value (**M**), and the captions can be read aloud while the run waits for the voice (**N**); a saved video can carry the notes, leave time for a voice, and come with its captions as a file. **Races** (`/race/`): several algorithms on one input, on a clock that counts operations, with a leaderboard and inputs chosen so that the usual winner loses. **How it grows:** a topic page runs its algorithm at doubling sizes in the browser and plots the operations against the textbook curve. **Where it came from, where it runs:** `catalog/practice/` gives each topic its first paper and year and up to three systems that use it today, each checked against a source. **Array against linked list in memory** is a new topic (665 in all) that walks both through a small cache. |
| 17. Finding your way, and coming back | **Done.** **Map** (`/map/`): every topic and what to understand first (`catalog/prerequisites.json`), laid out by depth, with search, courses as paths and a suggestion of what to open next. **Progress:** a topic counts as watched when a run is followed to its end; ticks on the catalog and the courses, kept in the browser, with export and import. **Reviews** (`/review/`): a topic whose predict-the-next-step questions were answered comes back after one day, then three, seven, sixteen and thirty-five. |
| 18. A lecture the class follows | **Done,** and running at `live.visualalgorithms.org`. `/live` is a small service (a Cloudflare Worker with one Durable Object per lecture). **Share live with the class** on the lecture page gives a six-letter code and a square to point a camera at; phones that open `/join/` follow the step on the lecturer's screen, stop by stop, and answer the player's questions, which are counted and shown when the lecturer gives the answer. Nobody is asked for a name. The site offers it only when the service answers, so deploying the service needs no new build of the site. |
| 19. A reason to come back | **Done.** **Algorithm of the day:** the home page opens with one topic running by itself, a different one each day and the same for every reader on the same date; every topic has its day before any comes round again (`web/site/src/lib/today.ts`). **Passing a topic:** a sitting of at least five of the player's questions with four in five right passes it, and the catalog and the map tick a passed topic differently from one only watched. **Points, levels, streaks and badges** (`web/site/src/lib/score.ts`, `badges.ts`): watching a run to its end earns 10, passing 30, and coming back days later and still knowing it 10, up to four times; the Progress page (`/me/`) shows the level, the streak of days, how far each module is, and badges for modules and courses finished. All of it is kept in the browser and needs no account. **The weekly challenge:** the home page and the progress page name five topics of one module, the same for every reader, from Monday to Monday in universal time; passing all five inside the week earns 50 points, and three badges count the weeks (`web/site/src/lib/challenge.ts`, one small file a week under `/challenge/`). **Badge cards:** every badge has a page of its own with a preview picture, and an earned one can be saved as a picture with its day, or shared as a link (`web/site/src/lib/card.ts`, `components/Share.astro`). |
| 20. Accounts and leaderboards | **Done, and switched on.** Signing in with Google or GitHub keeps one record of progress on every device and gives a place on a leaderboard: the world's, for this week and for all time, and private boards a lecturer starts for a class and shares by a six-letter code. The service is never told a name or an email address: it keeps a scrambled account number, a handle it makes up (`Patient Heap 4821`), and the progress record, and deletes all of it on request. The points are worked out by the same code the site uses, from the record the browser sends, so a made-up record can stay within what a real one could hold but cannot be told from one. Three things keep the boards fair all the same: the service credits a point when it first sees it, by its own clock and once only; it credits at most 2,000 points a day to one account; and a class's owner can remove a member, and the site's owner can hide an account from the world boards (`live/src/credits.js`, `live/README.md`, "Keeping the boards honest"). `live/ACCOUNTS.md` is what the service promises the site. |
| 21. A build that runs what a change touches | **Done.** `web/scripts/checks.mjs` says which files each group of browser checks depends on; a build runs a group only when one of those files has changed since the group last passed, and writes down what passed. A change to the words of a lesson runs a few minutes of checks, a change to the player runs them all. |
| 22. From a problem to an answer, for people and for agents | **Done;** the MCP server waits to be put on Cloudflare. **Which one should I use?** (`/choose/`): 111 common problems in 14 groups (`catalog/choose.json`), each with the two to five topics that solve it, what decides between them and the tempting wrong choice; a search by the reader's own words (`web/site/src/lib/choose.ts`), with no model behind it. Every entry was written against the topics' own lessons and code and then read by a second reviewer. **Coding interview patterns:** a course of 79 topics in 14 units, one pattern a unit. **For AI agents** (`/agents/`): the catalog as files for programs (`/agents/topics.json`, one file a topic with its lesson and its code in eight languages, `/llms.txt`), and `mcp/`, a Model Context Protocol server with four read-only tools (`recommend`, `search_topics`, `get_topic`, `compare_topics`) that reads those files, keeps nothing and asks nobody to sign in. It is a Cloudflare Worker built on the official SDK's stateless handler, tested against clients of the 2026-07-28 and the 2025 revisions of the protocol. **Counting visits:** Cloudflare Web Analytics, without cookies; the about page says what is counted. |

The catalog is the source of truth for what exists: `python3 tools/algoviz.py coverage` lists
every topic and the languages it is implemented in, and `python3 tools/algoviz.py check`
proves that every implementation of each produces the same trace.

Decisions taken (section 11): Three.js; a shared trace format with one web player;
open source on GitHub Pages. How to add a topic: [docs/adding-a-topic.md](docs/adding-a-topic.md).

---

## 1. Goals

| Goal | What it means in practice |
|---|---|
| Learn by watching | Any topic can be played, paused, stepped forwards and backwards, scrubbed and slowed down, with the executing source line highlighted. |
| Eight real implementations | Each topic has readable, idiomatic, tested reference code in all eight languages. The animation is driven by that code, not by a separate hand-made script. |
| Visually impressive, pedagogically honest | GPU-rendered scenes with a consistent visual language. Every colour and motion encodes something true about the execution. |
| Usable in a lecture hall | Projector-legible, keyboard/clicker driven, works offline, deep-linkable to an exact step, embeddable in slides and an LMS. |
| Useful to senior engineers | Notes on real-world behaviour: what the standard libraries actually use, cache effects, failure modes, measured operation counts. |

**Non-goals (for now):** a general-purpose code visualizer for arbitrary user programs, an
online judge, student accounts or grading, native mobile apps.

---

## 2. The central design decision: trace once, render everywhere

The requirement "each implementation must have a visual component" could be met by writing
a renderer per language (raylib for C++, a canvas wrapper for C#, and so on). That means
four renderers for every topic, four looks, and four times the graphics work. It is
rejected.

Instead, **each implementation emits a language-neutral trace of what it did, and a single
web player renders traces.**

```mermaid
flowchart LR
    subgraph impl["Reference implementations"]
        cpp["C++"]
        cs["C#"]
        java["Java"]
        py["Python"]
    end
    impl -->|"tracer library (one per language)"| trace[("Trace: versioned event stream")]
    trace --> conf{"Conformance check: all four match the golden trace"}
    trace --> timeline
    subgraph web["Web player"]
        timeline["Timeline engine"] --> scenes["Scene kit (GPU rendered)"]
        timeline --> code["Code panel with four language tabs"]
        timeline --> side["Narration, counters, state inspector"]
    end
```

Consequences of this choice:

- **One renderer, four drivers.** Graphics effort is spent once per *scene type*, not once
  per algorithm per language.
- **The trace is a correctness oracle.** For a given input, all four implementations must
  produce the same logical event stream. Porting an algorithm to another language becomes
  mechanically verifiable, which is what makes more than 700 implementations tractable.
- **Playback is a pure function of time.** The scene at step *t* is computed from the trace,
  never from fire-and-forget animations. This is what makes reverse stepping, scrubbing,
  deep links and frame-exact export possible.
- **Static hosting.** Traces for curated inputs are generated in CI and shipped as files.
  The site needs no server and works offline.

### 2.1 Keeping the teaching code readable

Instrumentation must not bury the algorithm. The rules:

1. Algorithms work on **traced structures**: an array, graph, queue, stack or priority
   queue that behaves like an ordinary container and records what is done to it. Reads,
   writes, pushes and pops need no extra code. Iterating a graph's neighbours records each
   edge inspection.
2. Array comparisons and exchanges go through `a.less(i, j)` and `a.swap(i, j)`. This is the
   convention Sedgewick's textbooks use (`less` and `exch`), so the code still reads like a
   textbook.
3. Anything else worth showing (a pivot choice, a recursive call, a settled node) is a
   single-line call such as `a.mark(i, "pivot")` or `t.enter("sort", lo=lo, hi=hi)`. The
   code panel can fade these lines.
4. Source line numbers are captured automatically at the call site
   (`std::source_location`, `[CallerLineNumber]`, `StackWalker`, Python frames). Nobody
   maintains line numbers by hand.
5. A tracer created with `Tracer.none()` records nothing, so tests run the same code
   untraced.

The partition step of quicksort, as shipped (Python shown; the other three have the same
shape):

```python
def partition(a: TracedArray, lo: int, hi: int) -> int:
    a.mark(hi, "pivot")
    i = lo
    for j in range(lo, hi):
        if a.less(j, hi):
            a.swap(i, j)
            i += 1
    a.swap(i, hi)
    a.mark(i, "done")
    return i
```

and the start of the trace it produces:

```json
{"trace": 1, "topic": "sorting/quicksort", "input": "random-16", "lang": "python"}
{"op": "array.new", "id": "a", "values": [41, 7, 88, 23, 64, 15, 97, 52], "line": 36}
{"op": "array.mark", "id": "a", "i": 7, "state": "pivot", "line": 24}
{"op": "array.compare", "id": "a", "i": 0, "j": 7, "line": 27}
{"op": "array.swap", "id": "a", "i": 0, "j": 0, "line": 28}
```

The format is specified in [spec/trace-v1.md](spec/trace-v1.md).

### 2.2 Cross-language determinism

Four languages must agree event for event. The trace specification therefore pins down:

- **Randomness.** One specified PRNG (SplitMix64) implemented in all four tracer libraries,
  with shared test vectors. No use of language-native RNGs in traced code.
- **Ordering.** No iteration over unordered containers in traced code; tie-breaking rules
  are explicit (for example, neighbours visited in ascending id order).
- **Integers.** Fixed widths stated in the spec; Python masks where overflow matters.
- **Floating point.** Structural events must match exactly. Float payloads are compared
  within a stated tolerance, because `exp` and `tanh` differ in the last bit across
  runtimes. This matters for neural networks and metaheuristics and is de-risked in Phase 0.

### 2.3 Live execution in the browser

Pre-recorded traces cover curated inputs. Custom inputs ("what if the array is already
sorted?") and live parameter changes ("raise the mutation rate") need the algorithm to run
in the browser:

| Language | Route | When |
|---|---|---|
| C++ | Emscripten to WebAssembly | Phase 2 |
| Python | Pyodide | Phase 2 |
| C# | .NET `browser-wasm` | Phase 4 |
| Java | TeaVM or CheerpJ (needs a spike) | Phase 4 |

Until all four run live, a custom-input run executes in one engine and still highlights
all four languages. Because the implementations are conformance-tested, a call-site
correspondence table (line in language A ↔ line in language B) can be derived from the
golden traces and validated in CI.

---

## 3. Technology choices

| Area | Choice | Why | Alternatives considered |
|---|---|---|---|
| Rendering | **Three.js** (WebGL 2 baseline, WebGPU where available) | One engine for 2D and 3D scenes; instancing for large inputs; post-processing; huge ecosystem | PixiJS (excellent but 2D only, no loss landscapes); Babylon.js (heavier, game-engine oriented); D3/SVG (low ceiling for scale and polish) |
| Layout maths | d3-force, d3-hierarchy, d3-scale | Proven graph and tree layout; used for maths only, not for drawing | Hand-rolled layouts |
| Player language | TypeScript | Type-checked trace schema shared with the spec | — |
| Site | Astro + MDX, player shipped as a `<algo-player>` web component | Static, content-first, embeddable anywhere | Next.js, Docusaurus |
| Code panel | Shiki (highlighting), KaTeX (maths) | Accurate grammars for all four languages | CodeMirror (only needed once code is editable) |
| C++ | C++20, CMake, CTest | `std::source_location`, concepts; no third-party dependencies | Catch2 |
| C# | .NET 10, xUnit | — | — |
| Java | Java 21, Gradle, JUnit 5 | — | — |
| Python | 3.12+, pytest, Hypothesis, ruff | Property-based tests against the standard library | — |
| Trace format | JSON Lines, described by JSON Schema, versioned; compact binary encoding added if size demands | Human-readable, diffable goldens | Protobuf from day one |
| Web tests | Vitest, Playwright visual regression | Catches rendering regressions per scene | — |
| CI and hosting | GitHub Actions, GitHub Pages | Static output; no server | — |

---

## 4. The scene kit: where the graphics budget goes

Roughly fifteen scene types cover the whole catalog. A topic's visualization is a layout of
scene panels bound to channels in its trace (Dijkstra = graph scene + priority-queue scene
+ distance table).

| # | Scene | Used by | Phase |
|---|---|---|---|
| 1 | Array / bars | Sorting, searching, two pointers, 1D DP, heaps-as-arrays | 0–1 |
| 2 | Grid / matrix | Pathfinding, DP tables, flood fill, N-Queens, mazes, sieve | 1 |
| 3 | Node-link graph | BFS, DFS, shortest paths, MST, flow | 0–1 |
| 4 | Tree | BST family, heaps, tries, segment trees, recursion trees, game trees | 1 |
| 5 | Linked structure | Linked lists, skip lists, hash chains | 1 |
| 6 | Buckets / hash table | Hashing, sets, Bloom filters, counting and radix sort | 1 |
| 7 | Stack / queue / call stack | Auxiliary panel for almost everything | 1 |
| 8 | Table / state inspector | Variables, distance tables, memo tables | 1 |
| 9 | String / tape | Pattern matching, automata, compression | 3 |
| 10 | Plot | Loss curves, fitness over generations, measured complexity | 2 |
| 11 | 2D plane | k-means, k-NN, convex hull, TSP, decision boundaries | 2 |
| 12 | 3D function landscape | Gradient descent, annealing, swarm methods | 2 |
| 13 | Population | Genetic algorithms, particle swarm, ant colony | 2 |
| 14 | Neural network | Perceptron, MLP forward pass and backpropagation, convolution | 2 |
| 15 | Spatial partition | k-d trees, quadtrees, sweep lines, Voronoi | 4 |

**Visual language (fixed in Phase 0, applied everywhere):** one colour meaning per state
(untouched, active, compared, settled, discarded) in a colour-blind-safe palette; motion
only where data actually moves; dark "stage" theme and a high-contrast projector theme;
reduced-motion mode; every scene readable from the back of a lecture hall.

---

## 5. Player and teaching features

| Feature | Phase |
|---|---|
| Play, pause, step forward and back, scrub, speed control | 1 |
| Code panel: four language tabs, synchronized line highlight, hide-instrumentation toggle | 1 |
| Narration captions per step, live operation counters (comparisons, writes, memory) | 1 |
| Input presets per topic: random, sorted, reversed, adversarial worst case | 1 |
| Lecture mode: full screen (the whole window on an iPhone, which gives no page the screen), large type, clicker and keyboard control | 1 |
| Deep links to topic + input + step | 1 |
| Custom inputs and live parameters via in-browser execution (done for the Python implementations: "Try your own input") | 2 |
| Compare mode: two algorithms side by side on the same input (done: `/compare/`) | 3 |
| Complexity lab: measured operation counts against *n* with fitted curves (done: `/lab/`, from `catalog/lab.json` and `tools/lab.py`) | 3 |
| "Predict the next step" prompts for active learning (done: the player's quiz button, key `Q`) | 3 |
| Embeds (iframe, Reveal.js, LMS) and PNG / GIF / video export for slides (PNG done: the player's camera button, key `S`, saves the step with its caption) | 3 |
| Course packs: playlists following common textbook orderings, with instructor notes (done: `/courses/`, from `catalog/courses.json`) | 3 |
| Offline (PWA) (done: a service worker keeps visited pages, and "How it works" can save the whole site), screen-reader step narration (done: captions are announced when stepping, the picture is kept in words beside the stage, key `D` reads it out), localization | 4 |

Each topic page also carries written content: intuition, the invariant that makes it
correct, complexity, common pitfalls, and an "in practice" section (for example: Python and
Java sort objects with Timsort; C++ `std::sort` is typically introsort).

---

## 6. Catalog

Tiers set priority inside each module. **Tier 1** is what a first data-structures and
algorithms sequence teaches; **Tier 2** is the standard upper-division and introductory AI
material; **Tier 3** is advanced, graduate-level or of specialist engineering interest.

<!-- catalog:start -->
| Module | Tier 1 | Tier 2 | Tier 3 |
|---|---|---|---|
| **A. Linear structures** | Static array · Dynamic array · Singly linked list · Doubly linked list · Stack · Queue · Deque · Circular buffer | Circular linked list · Skip list · LRU cache · Monotonic stack · Monotonic queue (sliding-window maximum) · Bitset · Sparse set | LFU cache · Rope · Gap buffer · Piece table · Unrolled linked list · Sparse matrix (CSR) · XOR linked list · Persistent list (path copying) |
| **B. Hashing and sets** | Hash table (chaining) · Hash table (open addressing) · Hash set · Hash map | Ordered set · Robin Hood hashing · Bloom filter · Disjoint set (union-find) · Double hashing · Heavy hitters (Misra-Gries) | Cuckoo hashing · Consistent hashing · Count-Min sketch · HyperLogLog · Extendible hashing · Linear hashing · Hopscotch hashing · Cuckoo filter · MinHash · Perfect hashing (FKS) · Quotient filter · SimHash · Hash array mapped trie · Streaming quantiles (KLL sketch) |
| **C. Trees and heaps** | Binary tree traversals · Binary search tree · Binary heap · Priority queue | AVL tree · Red-black tree · B-tree · Trie · Segment tree · Fenwick tree · d-ary heap · 2-3 tree · Tournament tree · Square-root decomposition | B+ tree · Splay tree · Treap · Interval tree · k-d tree · Quadtree · Binomial heap · Fibonacci heap · Radix tree · Merkle tree · Leftist heap · Skew heap · Pairing heap · AA tree · Scapegoat tree · Ternary search tree · Sparse table · Cartesian tree · Segment tree with lazy propagation · Order statistic tree · Lowest common ancestor (binary lifting) · Persistent segment tree · Min-max heap · Heavy-light decomposition · Centroid decomposition · Wavelet tree · van Emde Boas tree · R-tree |
| **D. Sorting** | Bubble sort · Selection sort · Insertion sort · Merge sort · Quicksort · Heapsort | Shellsort · Counting sort · Radix sort · Bucket sort · Three-way quicksort · Cocktail shaker sort · Comb sort · Gnome sort · Odd-even transposition sort · Pancake sort · Tree sort · Pigeonhole sort · Binary insertion sort | Timsort · Introsort · External merge sort · Bitonic sort · Cycle sort · Patience sort · Smoothsort · Strand sort · MSD radix sort · Dual-pivot quicksort · Stooge sort · Bogosort · Bead sort · Library sort · Flashsort · Batcher's odd-even mergesort |
| **E. Searching and selection** | Linear search · Binary search · Two pointers · Sliding window · Prefix sums and difference arrays | Lower and upper bound · Quickselect · Interpolation search · Exponential search · Ternary search · Jump search · Binary search on the answer · Floyd's cycle finding · Boyer-Moore majority vote · Dutch national flag · Saddleback search (sorted matrix) · Search in a rotated sorted array · Peak finding | Median of medians · Fibonacci search · Meet in the middle · k-th smallest of two sorted arrays · Fractional cascading · Learned index · Compressed posting lists and Roaring bitmaps |
| **F. Graphs** | Graph representations · Breadth-first search · Depth-first search · Dijkstra · A* · Topological sort · Connected components | Bellman-Ford · Floyd-Warshall · Prim · Kruskal · Cycle detection · Strongly connected components · Bipartite check · Greedy best-first search · Bidirectional search · Maze generation · Iterative deepening DFS · Stable matching (Gale-Shapley) · Hamiltonian path (backtracking) · Nearest-neighbour tour · Shortest paths in a DAG · Critical path method · Tree diameter · Karger's randomised min cut · Crowd pathfinding: flow fields and funnels | Bridges and articulation points · Edmonds-Karp max flow · Dinic max flow · Hopcroft-Karp matching · Eulerian path · Johnson all-pairs · Jump point search · PageRank · Graph colouring · IDA* · Borůvka's algorithm · Shortest Path Faster Algorithm · 2-SAT · Hungarian algorithm · Push-relabel max flow · Min-cost max flow · Stoer-Wagner minimum cut · Minimum arborescence (Chu-Liu/Edmonds) · D* Lite · Theta* · Yen's k shortest paths · Betweenness centrality (Brandes) · Label propagation communities · Dial's algorithm · k-core decomposition · Bron-Kerbosch maximal cliques · Edmonds blossom matching · Girvan-Newman communities · Approximation algorithms: vertex cover, set cover, Christofides |
| **G. Recursion, backtracking, divide and conquer** | Recursion and the call stack · Tower of Hanoi · Permutations and subsets · Flood fill · Combinations · Generating balanced parentheses | N-Queens · Sudoku solver · Karatsuba multiplication · Closest pair of points · Knight's tour (Warnsdorff) · Gray code · Maximum subarray (divide and conquer) · Counting inversions · Recursive fractals · Integer partitions · Josephus problem · Ackermann function · Word search (grid backtracking) | Strassen multiplication · Skyline problem · Dancing links (Algorithm X) |
| **H. Dynamic programming and greedy** | Fibonacci (memoization vs tabulation) · Coin change · 0/1 knapsack · Longest common subsequence · Activity selection · Minimum path sum | Edit distance · Longest increasing subsequence · Kadane maximum subarray · Matrix-chain multiplication · Rod cutting · Subset sum · Huffman coding · Fractional knapsack · Longest palindromic subsequence · Longest common substring · Word break · Unbounded knapsack · Weighted interval scheduling · Interval partitioning · Job sequencing with deadlines · Catalan numbers · Longest bitonic subsequence · Maximal square · Partition problem · Knuth-Plass line breaking · Seam carving | Held-Karp TSP · Optimal binary search tree · Viterbi · Palindrome partitioning · Egg dropping · Needleman-Wunsch alignment · Smith-Waterman alignment · Dynamic time warping · CYK parsing · Shortest common supersequence · Boolean parenthesization · Box stacking |
| **I. Strings** | Naive pattern matching · Run-length encoding | Knuth-Morris-Pratt · Rabin-Karp · Boyer-Moore-Horspool · LZW compression · Shunting-yard · Recursive descent parsing · LZ78 compression · Wildcard matching · Pratt parsing and a stack machine | Z algorithm · Aho-Corasick · Manacher · Suffix array · LZ77 compression · Regex via Thompson NFA · Boyer-Moore (good suffix) · Suffix automaton · Burrows-Wheeler transform · Move-to-front coding · Arithmetic coding · Backtracking regular expressions · Subset construction (NFA to DFA) · DFA minimisation · LCP array (Kasai) · Suffix tree (Ukkonen) · Earley parser · Myers diff · LR parsing · Asymmetric numeral systems |
| **J. Mathematical and numeric** | Euclid GCD · Sieve of Eratosthenes · Fast exponentiation · Fisher-Yates shuffle · Pascal's triangle · Bisection method · Horner's method | Extended Euclid · Newton's method · Monte Carlo estimation · Reservoir sampling · Linear congruential generator · Matrix exponentiation · Secant method · Trapezoid and Simpson's rules · Lagrange interpolation · Diffie-Hellman key exchange · Big integer arithmetic · Linear sieve · Continued fractions · Hamming code · Fourier epicycles · The alias method · Kahan summation · Shamir secret sharing | Miller-Rabin · Fast Fourier transform · RSA (toy) · Gaussian elimination · Chinese remainder theorem · Pollard's rho · Euler's totient sieve · Segmented sieve · LU decomposition · Power iteration · Runge-Kutta methods · Box-Muller transform · Baby-step giant-step · Jacobi and Gauss-Seidel iteration · QR decomposition (Gram-Schmidt) · CORDIC · Reed-Solomon code · Singular value decomposition |
| **K. Computational geometry** | Shoelace formula · Bresenham's line | Convex hull (Graham scan) · Segment intersection test · Point in polygon · Quickhull · Monotone chain hull · Midpoint circle · Cohen-Sutherland line clipping · Scanline polygon fill · Bézier curves (de Casteljau) · Xiaolin Wu's line · Catmull-Rom spline · Z-buffer rasterization · Space-filling curves: Z-order and Hilbert · Floyd-Steinberg dithering | Jarvis march · Sweep-line intersections · Voronoi and Delaunay · Rotating calipers · Ear clipping triangulation · Minimum enclosing circle (Welzl) · Sutherland-Hodgman polygon clipping · Chan's algorithm · Half-plane intersection · Ray tracing with a bounding-volume hierarchy · Edge detection and the Hough transform · Collision detection: SAT and GJK |
| **L. Optimization and metaheuristics** | Genetic algorithm · Gradient descent · Hill climbing | Simulated annealing · Particle swarm · Ant colony · 2-opt for TSP · Momentum and Adam · Branch and bound · Golden-section search · Stochastic gradient descent · Newton's method for minimization · Evolution strategy (1+1) · Successive halving · Warm-up and learning-rate schedules · Bin packing · Online algorithms: ski rental, secretary, paging | Differential evolution · Simplex method · Nelder-Mead · Tabu search · Coordinate descent · Conjugate gradient · Backtracking line search · Cross-entropy method · BFGS · Lagrange multipliers · Bayesian optimization |
| **M. Game and planning search** | — | Minimax · Alpha-beta pruning · Constraint satisfaction (backtracking + AC-3) · Expectimax · Beam search · Multi-armed bandits (UCB1) · Forward and backward chaining · Eight puzzle (A* with heuristics) · Nim and Sprague-Grundy · Policy gradient (REINFORCE) · Reward hacking in a gridworld · Thompson sampling · RRT motion planning · Regret matching | Monte Carlo tree search · Value iteration · Q-learning · Negamax with iterative deepening · Policy iteration · SARSA · DPLL SAT solver · Retrograde analysis · TD(0) learning · STRIPS planning · Tree search with a policy prior (PUCT) · Clause-learning SAT solver (CDCL) · Prolog-style resolution · Imitation learning and DAgger · Actor-critic · PPO clipping · Hierarchical task network planning · Dyna-Q: planning with a learned model |
| **N. Machine learning and neural networks** | Perceptron · Multilayer perceptron with backpropagation · k-means · Linear regression · Reverse-mode automatic differentiation | Logistic regression · k-nearest neighbours · Decision tree · Naive Bayes · Principal component analysis · Convolution · Hierarchical clustering · Softmax regression · Linear discriminant analysis · Apriori association rules · Denoising diffusion on a point cloud · Contrastive learning · Message passing in a graph network · Calibration and temperature scaling · Linear probe · Residual connections and normalisation · Adversarial examples · Shapley values · Conformal prediction · Magnitude pruning and the lottery ticket · Model merging and task vectors · Integrated gradients · ROC curves, AUC and precision-recall · k-fold cross-validation · Active learning | Support vector machine · DBSCAN · Random forest · Recurrent network · Self-attention · Gradient boosting · AdaBoost · Gaussian mixtures (EM) · Mean shift · k-medoids · Ridge and lasso regression · Autoencoder · Hopfield network · Self-organising map · LSTM · Word embeddings (skip-gram) · Kalman filter · Particle filter · Metropolis-Hastings · t-SNE · Isolation forest · Spectral clustering · Matrix factorization (recommendations) · Hidden Markov model training (Baum-Welch) · Gated recurrent unit · Superposition of features · Activation patching · Belief propagation · Sparse autoencoder · Double descent · Hamiltonian Monte Carlo |
| **O. Systems: operating, memory and distributed** | CPU scheduling (FCFS, SJF, SRTF) · Round-robin scheduling · Page replacement (FIFO, LRU, optimal) · Free-list allocation (first, best, worst fit) · Dining philosophers | Multilevel feedback queue · Clock page replacement · Banker's algorithm · Deadlock detection · Buddy allocator · Mark and sweep · Reference counting · Disk scheduling (SCAN) · Token bucket rate limiting · Lamport clocks · Sliding-window protocol · Peterson's algorithm · Readers-writers lock · Page tables and the TLB · Bully leader election · Branch predictor · Power of two choices · PID controller · CPU cache simulator · Array against linked list in memory · MapReduce | Adaptive replacement cache · Bakery algorithm · Copying collector (Cheney) · Tri-colour incremental marking · Vector clocks · Raft leader election · Two-phase commit · Gossip protocol · Log-structured merge tree · TCP congestion control · Distance-vector routing · Rendezvous hashing · Slab allocator · Write-ahead logging · Multiversion concurrency control · Chandy-Lamport snapshot · Paxos · Lock-free queue · MESI cache coherence · Tomasulo's algorithm · Fair spinlocks and read-copy-update · Quorum replication · Practical Byzantine fault tolerance · Generational garbage collection |
| **P. Simulation and procedural generation** | Conway's Game of Life · Random walks | Elementary cellular automata · Langton's ant · Percolation · Boids · Perlin noise · L-systems · Forest-fire model · Schelling segregation · SIR epidemic model · Predator-prey (Lotka-Volterra) · Marching squares · Diamond-square terrain | Abelian sandpile · Diffusion-limited aggregation · Ising model · Wave function collapse · Poisson-disc sampling · Verlet integration · Barnes-Hut n-body · Worley noise · Reaction-diffusion (Gray-Scott) · Slime mould simulation |
| **Q. Language models and retrieval** | Byte-pair encoding tokenizer · N-gram language model · Temperature, top-k and top-p sampling · Embedding similarity search · Retrieval-augmented generation | Chunking text for retrieval · BM25 keyword ranking · Hybrid search (reciprocal rank fusion) · Constrained decoding for structured output · Weight quantization · Context compaction · Prompt caching · Key-value cache in generation · Causal multi-head attention · Speculative decoding · Continuous batching · Context packing as a knapsack · Semantic cache · Paged KV cache | HNSW vector index · Reranking for diversity (MMR) · Knowledge distillation · Low-rank adaptation (LoRA) · Repo map · Rotary position encoding · Mixture-of-experts routing · Watermarking generated text · Online softmax and tiled attention · State-space models · Preference learning: reward models and DPO · Product quantization for vector search |
| **R. AI agents: loops, evaluation and safety** | The agent loop · pass@k and pass^k | Prompt chaining · Routing · Parallelization and voting · Orchestrator and workers · Evaluator-optimizer loop · Task graph and shared task list · Edit formats: search and replace · Permission rules · Elo ratings from pairwise comparisons · Traces and spans · Retry with exponential backoff and jitter · Lethal trifecta check (taint tracking) · Property-based testing and shrinking · Tree of thoughts · Agent memory: scoring what to recall · Parsing streamed tool arguments · Circuit breaker · Idempotency keys · Work stealing · File leases with heartbeats · Paired bootstrap: is the difference real? · Sequential testing · False discovery control · Contamination check · Reflexion: retrying with a lesson · Hedged requests · Snapshots and rewind · Contract-net task allocation · Voting rules for aggregating judges · Capability tokens with caveats | Durable execution (checkpoint and replay) · Tool search · Merge queue · Calibrating an LLM judge (Cohen's kappa) · Time horizon (50% success length) · Model routing by cascade · Tamper-evident audit log (hash chain) · Secret scanning by entropy · Mutation testing · Saga with compensation · Item response theory |
| **S. Developer tools: versions, builds and analysis** | Bisecting a commit history | Delta debugging · Three-way merge · Coverage-guided fuzzing · Trigram index for code search · Merkle tree sync · Incremental build · Typosquat check · Taint tracking · Git object store · Rebasing commits · Line blame · Content-defined chunking · Test impact selection · Automated program repair · Log template mining | Text CRDT · Dataflow analysis (reaching definitions) · Type inference by unification · SSA construction · Register allocation · Abstract interpretation with intervals · Symbolic execution · E-graphs and equality saturation · Datalog evaluation · Dependency resolution · Syntax-tree diff · Operational transformation · Program synthesis by example |
<!-- catalog:end -->

**Totals:** 80 Tier 1 + 288 Tier 2 + 297 Tier 3 = **665 topics**, which is
5,320 implementations across eight languages. The catalog is a starting point; pilots with
instructors (Phase 1 onward) will reorder and amend it.

---

## 7. Repository layout

Each language is an ordinary project that opens cleanly in its native IDE. A metadata
catalog ties the four implementations of a topic together.

```
algorithms/
├── spec/                  Trace schema, event vocabulary, PRNG spec and test vectors
├── catalog/
│   └── sorting/quicksort/
│       ├── topic.json     Id, tier, summary, complexity, presets, source paths
│       ├── lesson.md      Explanation, invariant, pitfalls, in-practice notes
│       ├── inputs/        Preset inputs
│       └── golden/        Canonical traces per input
├── impl/
│   ├── cpp/               CMake project: tracer library + algorithms + tests
│   ├── csharp/            .NET solution: tracer library + algorithms + tests
│   ├── java/              Gradle project: tracer library + algorithms + tests
│   └── python/            Package: tracer library + algorithms + tests
├── web/
│   ├── player/            Timeline engine, scene kit, <algo-player> component
│   └── site/              Astro site, generated from catalog/
├── tools/                 Scaffolder, trace recorder, conformance and fuzz runner, coverage report
└── .github/workflows/     Build, test, conformance, visual regression, deploy
```

---

## 8. Definition of done for a topic

A topic ships only when all of the following hold. CI publishes a topic × language coverage
matrix so progress is always visible.

1. Four implementations exist, pass lint, and follow the shared structure.
2. The Python reference has property-based tests against an oracle: the standard library,
   or an independent and obviously correct implementation.
3. For every preset input, all four produce the golden trace (floats within tolerance), and
   all four agree with each other on randomly generated inputs (`tools/algoviz.py fuzz`).
   Together with item 2 this tests every language on arbitrary input without writing each
   test four times.
4. Scene bindings, narration captions and operation counters are in place; a visual
   regression snapshot is recorded.
5. The lesson page is complete: intuition, invariant, complexity, pitfalls, in practice,
   references.
6. Keyboard, reduced-motion and projector-theme checks pass.
7. A second person has reviewed it for pedagogical correctness.

---

## 9. Phases

Durations assume two to three engineers with AI coding assistance and a part-time designer.
They are sizing estimates, not commitments; Phase 0 exists largely to replace them with
measured numbers.

### Phase 0 — Foundations and vertical slice (3–4 weeks)

Prove the architecture end to end before building breadth.

- Trace spec v0: schema, event vocabulary for arrays and graphs, PRNG with test vectors.
- Tracer library in each of the four languages.
- Quicksort and breadth-first search implemented four times, producing identical traces.
- Minimal player: array and graph scenes, play/pause/step, four-tab code panel.
- Art direction: palette, motion rules, typography, stage and projector themes.
- CI: build and test all four languages, conformance check, deploy a preview site.
- Spikes: float conformance (a perceptron trained in all four languages), Emscripten and
  Pyodide live execution, trace size at large *n*.

**Exit:** two topics play in the browser from traces generated by all four languages; the
float spike has a pass/fail answer; time to port one algorithm across languages is measured.

### Phase 1 — Platform and classic core (10–12 weeks)

- Timeline engine complete: reverse, scrub, keyframes, speed, deep links.
- Scenes 1–8. Site shell, navigation, search, lesson template.
- Scaffolding tool: one command creates the four stubs, tests, catalog entry and lesson.
- Lecture mode. Coverage matrix published by CI.
- Content: Tier 1 of modules A–J (the classic core, including A*).

**Exit:** public alpha; every shipped topic meets the definition of done; one or two
instructors are using it in a real course and giving feedback.

### Phase 2 — AI and optimization showcase (6–8 weeks)

The most visually striking material and the highest technical risk, so it comes early.

- Scenes 10–14: plot, 2D plane, 3D landscape, population, neural network.
- Live in-browser execution for C++ and Python; custom inputs and parameter controls
  (learning rate, mutation rate, population size) for every shipped topic.
- Content: Tier 1 of modules L and N, plus simulated annealing, particle swarm, minimax
  and alpha-beta from Tier 2.

**Exit:** a genetic algorithm and a neural network can be trained live in the browser with
adjustable parameters, in any of the four language views.

### Phase 3 — The full standard curriculum (10–12 weeks)

- Scene 9 (strings). Compare mode, complexity lab, prediction prompts.
- Embeds and export for slides. Course packs with instructor notes.
- Content: all remaining Tier 2 topics.

**Exit:** the guide covers a complete undergraduate algorithms course and an introductory
AI course; a version 1.0 is tagged.

### Phase 4 — Advanced topics and the long tail (10–12 weeks, then ongoing)

- Scene 15 (spatial partition). Tier 3 content across all modules.
- Live execution for C# and Java. Offline PWA, screen-reader narration, localization.
- Contributor guide and review process so outside contributions meet the definition of done.

**Exit:** catalog complete; adding a topic on an existing scene takes under a day.

### Milestone summary

| Phase | Outcome | Topics shipped (cumulative) |
|---|---|---|
| 0 | Architecture proven on two topics | 2 |
| 1 | Classic core, public alpha | 47 |
| 2 | Genetic algorithms and neural networks, live execution | 58 |
| 3 | Standard curriculum complete, v1.0 | 124 |
| 4 | Advanced material, all four languages live | 181 |

---

## 10. Risks

| Risk | Mitigation |
|---|---|
| **Scope.** More than 700 implementations. | Tiers; scene reuse; scaffolding; the golden trace makes ports verifiable, so AI-assisted porting is safe; nothing ships outside the definition of done. |
| **Instrumentation hurts readability.** | Traced containers and a small, fixed helper vocabulary; hide-instrumentation toggle; readability is a review criterion. |
| **Languages disagree** on ordering, randomness or floats. | Rules in the spec (section 2.2); conformance in CI from the first commit; float spike in Phase 0. |
| **Idiomatic code vs parallel structure.** Idiomatic Python does not look like idiomatic C++. | Only traced operations must line up; everything between them is free. Lessons show the idiomatic library call (`heapq`, `std::priority_queue`) alongside. |
| **Spectacle over clarity.** | Visual language fixed up front; each effect must encode state; instructor pilots from Phase 1. |
| **Trace size and frame rate** at large *n*. | Teaching-sized presets; keyframes; instanced rendering; compact encoding; an aggregated "large input" view. |
| **Java and C# in the browser** are heavy. | Deferred to Phase 4; pre-recorded traces and the correspondence table cover them until then. |
| **Errors in a teaching aid** damage trust. | Property tests against library oracles; second-person review; visible issue link on every page. |

---

## 11. Decisions needed

Each has a recommendation; the plan above assumes the recommendation is accepted.

1. **Rendering engine.** Recommended: Three.js.
2. **How each language drives the visuals.** Recommended: shared trace format and one web
   player (section 2), rather than a renderer per language.
3. **Live execution scope.** Recommended: C++ and Python in Phase 2; C# and Java in Phase 4.
4. **Audience and hosting.** Recommended: open source, public static site on GitHub Pages.
5. **Licence.** Recommended: MIT for code, CC BY 4.0 for lesson content.
6. **Catalog priorities.** Which course should the first instructor pilot target?
7. **Team and timeline.** The estimates in section 9 scale roughly linearly with implementers
   once Phase 1 is complete.

---

## 12. First two weeks

1. Write trace spec v0 and the PRNG test vectors.
2. Build the Python tracer and quicksort; record the first golden trace.
3. Port tracer and quicksort to C++, C# and Java until all four match the golden.
4. Stand up the Three.js array scene and play the trace with the code panel.
5. Wire CI: four language builds, conformance, preview deploy.
6. Review the look on a projector and fix the visual language.
