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

    @Test
    void runnerFindsTopicsByName() throws Exception {
        assertNotNull(Runner.findTopic("sorting/quicksort"));
        assertNotNull(Runner.findTopic("graphs/breadth-first-search"));
    }
}
