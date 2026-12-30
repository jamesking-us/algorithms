# Visual Algorithms

A teaching aid for college professors and senior engineers. Every commonly taught algorithm
and data structure, implemented in eight languages (Python, C++, C#, Java, TypeScript, Go, Rust and C), and
watchable as it executes in a web-based rendering.

**Live site: [visualalgorithms.org](https://visualalgorithms.org)**

Every animation is a recording of real code. Each implementation emits a language-neutral
**trace** of what it did; one web player renders traces. Every language a topic is implemented
in must produce the same trace for the same input, which is checked in CI.

- [ROADMAP.md](ROADMAP.md): the plan, the catalog of 665 topics and what is done so far
- [docs/adding-a-topic.md](docs/adding-a-topic.md): how to add a topic, and how to port one to
  another language
- `docs/lang-<language>.md`: each newer language's tracer library and porting notes, such as
  [docs/lang-typescript.md](docs/lang-typescript.md)
- [spec/trace-v1.md](spec/trace-v1.md): the trace format
- [mcp/README.md](mcp/README.md): the catalog as tools for AI agents, at `https://mcp.visualalgorithms.org/mcp`

## Layout

```
spec/        Trace format and shared random-number test vectors
catalog/     One folder per topic: metadata, inputs, golden traces, lesson
impl/        One project per language: tracer library, topics, tests
web/player/  The player: state model, Three.js stage and scenes
web/site/    The Astro site, generated from catalog/
live/        The service of live lectures, accounts and leaderboards (a Cloudflare Worker)
mcp/         The catalog as tools for AI agents (an MCP server, another Worker)
tools/       Record, check, fuzz and export traces
```

## Working on it

You need Python 3.12+, a C++20 compiler with CMake and Ninja, .NET 10, JDK 21 with Gradle,
Node 22 (22.18 or later, which runs TypeScript directly), Go 1.24, Rust with Cargo and a C11
compiler. A language whose toolchain is missing can be left out with `--langs`.

```sh
python3 tools/algoviz.py check       # every language against the golden traces
python3 tools/algoviz.py fuzz        # every language against each other on random inputs
python3 tools/algoviz.py coverage    # topic x language matrix

python3 -m pytest impl/python                                   # Python tests
cmake -S impl/cpp -B build/cpp -G Ninja && cmake --build build/cpp && ctest --test-dir build/cpp
dotnet test impl/csharp/Algoviz.Tests
gradle -p impl/java test
(cd impl/typescript && npm ci && npm test)                      # TypeScript tests and type check

cd web && npm install
python3 ../tools/algoviz.py export site/public/traces           # traces for the site
npm run dev                                                     # http://localhost:4321
npm run typecheck && npm test
npm run build && npm run cards                                  # the site in dist/, then its link preview images
npm run smoke                                                   # the built site in a real browser: editing, lectures, handouts, video
npm run checks plan                                             # which of those checks a build would run for the last commit
(cd ../live && npm ci && npm test)                              # the service of live lectures, accounts and leaderboards, on this machine
(cd ../mcp && npm ci && npm test)                               # the tools for AI agents, as three kinds of client see them
npm run audit                                                   # every animation on three screens; report in web/.cache/audit/report.html
```

## License

© 2027 James King. The code is under the [MIT License](LICENSE): use it, adapt it and teach with it freely.
The written content (lessons, topic descriptions and the site's text) is under
[CC BY-NC 4.0](LICENSE-CONTENT.md): share and adapt it for any non-commercial purpose, teaching included,
with credit to Visual Algorithms.
