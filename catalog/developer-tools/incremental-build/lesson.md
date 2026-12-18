## The idea

A project is built from many **targets**: object files, libraries, programs. Each target is
made from its own source and from the outputs of the targets it depends on. After one small
edit, rebuilding everything wastes almost all of the time. An **incremental build** rebuilds
only what the edit can have affected.

The rule shown uses hashes. At every build, each target records two things: the hash of all
its inputs (its source and its dependencies' outputs) and the hash of its output. At the
next build, the targets are visited in dependency order, each after everything it needs. If
the hash of a target's inputs equals the recorded one, nothing it is made from has changed,
and its old output is reused: a **cache hit**. Otherwise it is rebuilt, and its new output
hash is what the targets above it will see.

That last step gives the **early cut-off**. If a rebuilt target produces exactly the output
it had before, the targets above it see unchanged inputs and are cache hits. The rebuild
stops spreading.

The `targets` graph has an arrow from each target to the targets built from it; `util` is
used by everything and `app` is the final program. The `hashes` table shows, for each
target, the input hash recorded at the last build and the one computed now, then the old
and new output hash. Compare the first two columns to see why a target was or was not
rebuilt. `seconds of work` adds up a cost given to each target in the input.

The bookkeeping is real. The compiler is a stand-in: its "output" is a hash of the source
with comments removed, combined with the outputs of the dependencies. The seconds are
invented to make the saving visible and are not measurements of anything.

## Why it works

A build step is treated as a function: the same inputs give the same output. So an output
made earlier from inputs with the same hash is as good as a new one. Visiting targets in
dependency order means that when a target is checked, the outputs it depends on are already
final for this build.

- **edit-to-one-module**: `net` gains an argument. Its input hash changes and it is rebuilt.
  `api` uses `net`, and `app` uses `api`, so both follow. The other four are cache hits:
  3 of 7 targets, 19 of 35 seconds.
- **edit-to-a-shared-leaf**: `util` changes in a way that changes its output. Everything is
  built from `util`, so all seven are rebuilt. An incremental build cannot help with an
  edit to something everything depends on.
- **comment-only-edit**: only a comment in `util` changes. Its input hash differs, so it is
  rebuilt, but the output comes out the same, and all six targets above it are cache hits.
- **comment-only-edit-by-timestamp**: the same edit under the older rule, "rebuild if any
  input is newer than the output". `util` is rebuilt, which makes its output newer than
  everything above it, and all seven targets are rebuilt to produce exactly the outputs
  they already had.

## Cost

Every build checks every target once and looks at every dependency edge once, O(V + E)
checks, and hashes the sources. That is the fixed price even when nothing changed. On top
of it come the targets that are actually rebuilt, which is where the time goes. The stored
state is two hashes per target. With hashes as keys, the outputs can also be kept in a
shared store, so that a target built once on any machine is a cache hit everywhere.

## Pitfalls

- **Undeclared inputs give wrong builds.** If a target reads a file, an environment
  variable or a tool version that is not among its declared inputs, a change to it leaves
  the hash unchanged and a stale output is reused. The build succeeds and the program is
  wrong. This is the reason build systems try to run each step in isolation.
- **Outputs must be reproducible.** A compiler that embeds the time of day in its output
  never produces the same bytes twice, and the early cut-off never fires.
- **Timestamps mislead in both directions.** They rebuild after edits that change nothing,
  as the last input shows, and they miss changes when a file is restored with an old date
  or clocks disagree between machines.
- **Hashing is not free.** Reading every source to hash it on every build is itself slow in
  a large tree. Real systems use the file's size and modification time to decide whether
  a hash needs recomputing.
- **Some edits touch everything.** A change to a widely used header rebuilds the world
  under any rule. Keeping such files small and stable is a design matter.

## In practice

`make` introduced the timestamp rule in the 1970s and it is still widely used. Newer build
systems use content hashes, share a cache of outputs between machines, and apply the same
idea to test results: a test whose inputs have not changed is not run again. Compilers do
it internally at the level of functions. The order in which targets are visited is a
topological order, covered in the graphs module. A coding agent works in a loop of edit,
build and test, repeated many times in a session, so the price of one iteration matters
more to it than to a person. With an incremental build and cached tests, a one-line change
is checked in seconds. The first pitfall is the one an agent must watch for: a stale cache
reports success for code that was never rebuilt.
