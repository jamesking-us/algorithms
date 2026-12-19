# Visual Algorithms

A teaching aid for college professors and senior engineers. Every commonly taught algorithm
and data structure, implemented in C++, C#, Java and Python, and watchable as it executes in
a web-based rendering.

**Live site: [visualalgorithms.org](https://visualalgorithms.org)**

Every animation is a recording of real code. Each implementation emits a language-neutral
**trace** of what it did; one web player renders traces. All four languages must produce the
same trace for the same input, which is checked in CI.

- [ROADMAP.md](ROADMAP.md): the plan, the catalog of 664 topics and what is done so far
- [docs/adding-a-topic.md](docs/adding-a-topic.md): how to add a topic
- [spec/trace-v1.md](spec/trace-v1.md): the trace format

## Layout

```
spec/        Trace format and shared random-number test vectors
catalog/     One folder per topic: metadata, inputs, golden traces, lesson
impl/        The four language projects: tracer library, topics, tests
web/player/  The player: state model, Three.js stage and scenes
web/site/    The Astro site, generated from catalog/
tools/       Record, check, fuzz and export traces
```

## Working on it

You need Python 3.12+, a C++20 compiler with CMake and Ninja, .NET 10, JDK 21 with Gradle,
and Node 22.

```sh
python3 tools/algoviz.py check       # every language against the golden traces
python3 tools/algoviz.py fuzz        # every language against each other on random inputs
python3 tools/algoviz.py coverage    # topic x language matrix

python3 -m pytest impl/python                                   # Python tests
cmake -S impl/cpp -B build/cpp -G Ninja && cmake --build build/cpp && ctest --test-dir build/cpp
dotnet test impl/csharp/Algoviz.Tests
gradle -p impl/java test

cd web && npm install
python3 ../tools/algoviz.py export site/public/traces           # traces for the site
npm run dev                                                     # http://localhost:4321
npm run typecheck && npm test
```
