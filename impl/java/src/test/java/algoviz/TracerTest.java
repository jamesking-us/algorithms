package algoviz;

import static org.junit.jupiter.api.Assertions.assertArrayEquals;
import static org.junit.jupiter.api.Assertions.assertEquals;
import static org.junit.jupiter.api.Assertions.assertNotNull;
import static org.junit.jupiter.api.Assertions.assertTrue;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.List;
import org.junit.jupiter.api.Test;

/** Tests for the tracer library itself: the PRNG against the shared vectors, JSON, events. */
class TracerTest {
    @Test
    void prngMatchesSharedVectors() throws Exception {
        Json spec = Json.parse(Files.readString(Path.of(System.getProperty("spec.dir"), "prng-vectors.json")));
        assertTrue(spec.get("vectors").size() > 0);
        for (Json vector : spec.get("vectors").asList()) {
            long seed = Long.parseUnsignedLong(vector.get("seed").asString());
            Prng a = new Prng(seed);
            for (Json expected : vector.get("next_u64").asList()) {
                assertEquals(Long.parseUnsignedLong(expected.asString()), a.nextU64());
            }
            Prng b = new Prng(seed);
            for (Json expected : vector.get("next_int_100").asList()) {
                assertEquals(expected.asInt(), b.nextInt(100));
            }
            Prng c = new Prng(seed);
            for (Json expected : vector.get("next_double").asList()) {
                assertEquals(expected.asDouble(), c.nextDouble());
            }
            Prng d = new Prng(seed);
            List<Integer> items = new ArrayList<>(List.of(0, 1, 2, 3, 4, 5, 6, 7, 8, 9));
            d.shuffle(items);
            assertArrayEquals(vector.get("shuffle_0_to_9").asIntArray(), items.stream().mapToInt(i -> i).toArray());
            Prng g = new Prng(seed);
            for (Json expected : vector.get("next_gaussian").asList()) {
                assertEquals(expected.asDouble(), g.nextGaussian());
            }
        }
    }

    @Test
    void fmathMatchesSharedVectors() throws Exception {
        Json functions = Json.parse(Files.readString(Path.of(System.getProperty("spec.dir"), "fmath-vectors.json")))
                .get("functions");
        java.util.Map<String, java.util.function.DoubleUnaryOperator> all = java.util.Map.of(
                "exp", Fmath::exp, "log", Fmath::log, "sin", Fmath::sin,
                "cos", Fmath::cos, "tanh", Fmath::tanh, "sigmoid", Fmath::sigmoid);
        for (var function : all.entrySet()) {
            Json cases = functions.get(function.getKey());
            assertTrue(cases.size() > 0);
            for (Json entry : cases.asList()) {
                assertEquals(Double.doubleToLongBits(entry.get(1).asDouble()),
                        Double.doubleToLongBits(function.getValue().applyAsDouble(entry.get(0).asDouble())),
                        function.getKey() + "(" + entry.get(0).asDouble() + ")");
            }
        }
    }

    @Test
    void jsonParses() {
        Json value = Json.parse("{\"a\":[1,-2,3.5,true,null],\"s\":\"q\\\"\\n\\u00e9\",\"o\":{\"k\":1e-7}}");
        assertEquals(1, value.get("a").get(0).asInt());
        assertEquals(3.5, value.get("a").get(2).asDouble());
        assertTrue(value.get("a").get(4).isNull());
        assertEquals("q\"\né", value.get("s").asString());
        assertEquals(1e-7, value.get("o").get("k").asDouble());
        assertTrue(value.get("missing").isNull());
    }

    @Test
    void eventsCarryLineNumbers() {
        StringBuilder out = new StringBuilder();
        Tracer t = new Tracer(out);
        TracedArray a = t.array("a", new int[] {3, 1, 2});
        assertTrue(a.less(1, 0));
        a.swap(0, 1);
        assertArrayEquals(new int[] {1, 3, 2}, a.toArray());
        String[] lines = out.toString().split("\n");
        assertEquals(3, lines.length);
        for (String line : lines) {
            assertTrue(Json.parse(line).get("line").asInt() > 0);
        }
    }

    @Test
    void disabledTracerStillWorks() {
        TracedArray a = Tracer.none().array("a", new int[] {2, 1});
        a.swap(0, 1);
        assertArrayEquals(new int[] {1, 2}, a.toArray());
    }

    /** The calls behind spec/tracer-vectors.json, as in impl/python/tests/test_tracer_extensions.py. */
    private static void recordExtensions(Tracer t) {
        TracedGraph g = t.emptyGraph("history", true, "layers");
        int a = g.addNode("A");
        int b = g.addNode("B", 0.5, 0.25);
        g.addEdge(a, b);
        int c = g.addNode("C");
        g.addEdge(b, c, 2.5);
        g.addEdge(a, c);
        g.removeEdge(a, b);
        assertEquals(3, g.size());
        assertEquals(List.of(new TracedGraph.Edge(1, 2, 2.5), new TracedGraph.Edge(0, 2, 1)), g.edges());
        List<Integer> next = new ArrayList<>();
        for (int v : g.neighbors(a)) {
            next.add(v);
        }
        assertEquals(List.of(2), next);

        TracedGraph h = t.graph("h",
                Json.parse("{\"directed\":false,\"nodes\":[{\"label\":\"X\"},{\"label\":\"Y\"}],\"edges\":[[0,1]]}"),
                "layers-down");
        h.removeEdge(1, 0);
        assertTrue(h.edges().isEmpty());

        TracedPlot chart = t.plot("chart", List.of("cost", "queue"), "step", "size",
                new PlotOptions().logY().yRange(1, 1000).steps("queue"));
        chart.add("queue", 1, 4);
        chart.reference("budget", 250.5);
        chart.clearReference("budget");

        TracedPlane plane = t.plane("region", Json.parse("{\"x_min\":0,\"x_max\":1,\"y_min\":0,\"y_max\":1}"));
        plane.setField(2, 2, (x, y) -> x + y, false, 0, 4);
        plane.path("box", List.of(new double[] {0.25, 0.25}, new double[] {0.75, 0.25}, new double[] {0.75, 0.75}),
                false, "tree", true);

        TracedSymbolQueue q = t.symbolQueue("ready");
        q.push("P1");
        q.push("P2");
        assertEquals("P1", q.pop());
        TracedSymbolList words = t.symbolList("words");
        words.append("cat");
        TracedSymbolPriorityQueue jobs = t.symbolPriorityQueue("jobs");
        jobs.push("b", 2);
        jobs.push("a", 2);
        jobs.push("c", 1);
        assertEquals("c", jobs.pop());
        assertEquals("a", jobs.pop());

        TracedArray counts = t.labelledArray("counts", new int[] {3, 0, 2}, List.of("a", "b", "c"));
        counts.swap(0, 2);
    }

    /** Key order kept, numbers compared as numbers, the line left out. */
    private static String canonical(Object value) {
        if (value instanceof Json json) {
            return canonical(json.raw());
        }
        if (value instanceof Number number) {
            return Double.toString(number.doubleValue());
        }
        if (value instanceof List<?> list) {
            StringBuilder out = new StringBuilder("[");
            for (Object item : list) {
                out.append(canonical(item)).append(',');
            }
            return out.append(']').toString();
        }
        if (value instanceof java.util.Map<?, ?> map) {
            StringBuilder out = new StringBuilder("{");
            for (var entry : map.entrySet()) {
                if (!entry.getKey().equals("line")) {
                    out.append(entry.getKey()).append(':').append(canonical(entry.getValue())).append(',');
                }
            }
            return out.append('}').toString();
        }
        return value == null ? "null" : value instanceof String text ? '"' + text + '"' : value.toString();
    }

    @Test
    void extensionsMatchSharedVectors() throws Exception {
        StringBuilder out = new StringBuilder();
        recordExtensions(new Tracer(out));
        List<String> actual = new ArrayList<>();
        for (String line : out.toString().split("\n")) {
            Json event = Json.parse(line);
            assertTrue(event.get("line").asInt() > 0);
            actual.add(canonical(event));
        }
        List<String> expected = new ArrayList<>();
        Json vectors = Json.parse(Files.readString(Path.of(System.getProperty("spec.dir"), "tracer-vectors.json")));
        for (Json event : vectors.get("events").asList()) {
            expected.add(canonical(event));
        }
        assertEquals(expected, actual);
    }

    @Test
    void runnerFindsTopicsByName() throws Exception {
        assertNotNull(Runner.findTopic("sorting/quicksort"));
        assertNotNull(Runner.findTopic("graphs/breadth-first-search"));
    }
}
