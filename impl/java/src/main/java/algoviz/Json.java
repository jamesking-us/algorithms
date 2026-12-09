package algoviz;

import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/** A minimal JSON value, parser and writer. Enough for trace events and topic inputs. */
public final class Json {
    private final Object value; // null, Boolean, Long, Double, String, List<Json>, Map<String, Json>

    private Json(Object value) {
        this.value = value;
    }

    public static Json parse(String text) {
        Parser parser = new Parser(text);
        Json result = parser.value();
        parser.skipSpace();
        if (parser.pos != text.length()) {
            throw parser.fail("unexpected trailing text");
        }
        return result;
    }

    public boolean isNull() {
        return value == null;
    }

    public boolean asBoolean() {
        return (Boolean) value;
    }

    public int asInt() {
        return ((Number) value).intValue();
    }

    public long asLong() {
        return ((Number) value).longValue();
    }

    public double asDouble() {
        return ((Number) value).doubleValue();
    }

    public String asString() {
        return (String) value;
    }

    @SuppressWarnings("unchecked")
    public List<Json> asList() {
        return (List<Json>) value;
    }

    public int size() {
        return value instanceof Map<?, ?> map ? map.size() : asList().size();
    }

    public Json get(int index) {
        return asList().get(index);
    }

    /** Member of an object; a null value if the key is absent. */
    @SuppressWarnings("unchecked")
    public Json get(String key) {
        Json member = ((Map<String, Json>) value).get(key);
        return member == null ? new Json(null) : member;
    }

    public boolean has(String key) {
        return !get(key).isNull();
    }

    public int[] asIntArray() {
        return asList().stream().mapToInt(Json::asInt).toArray();
    }

    /** The underlying value, as the tracer writes it. */
    Object raw() {
        return value;
    }

    /** Write any traceable value as JSON. */
    static void write(StringBuilder out, Object v) {
        if (v == null) {
            out.append("null");
        } else if (v instanceof Json json) {
            write(out, json.value);
        } else if (v instanceof Boolean || v instanceof Integer || v instanceof Long) {
            out.append(v);
        } else if (v instanceof Double d) {
            out.append(d.doubleValue());
        } else if (v instanceof String s) {
            writeString(out, s);
        } else if (v instanceof int[] ints) {
            out.append('[');
            for (int k = 0; k < ints.length; k++) {
                if (k > 0) {
                    out.append(',');
                }
                out.append(ints[k]);
            }
            out.append(']');
        } else if (v instanceof double[] doubles) {
            out.append('[');
            for (int k = 0; k < doubles.length; k++) {
                if (k > 0) {
                    out.append(',');
                }
                out.append(doubles[k]);
            }
            out.append(']');
        } else if (v instanceof List<?> list) {
            out.append('[');
            for (int k = 0; k < list.size(); k++) {
                if (k > 0) {
                    out.append(',');
                }
                write(out, list.get(k));
            }
            out.append(']');
        } else if (v instanceof Map<?, ?> map) {
            out.append('{');
            boolean first = true;
            for (Map.Entry<?, ?> entry : map.entrySet()) {
                if (!first) {
                    out.append(',');
                }
                first = false;
                writeString(out, (String) entry.getKey());
                out.append(':');
                write(out, entry.getValue());
            }
            out.append('}');
        } else {
            throw new IllegalArgumentException("cannot trace a value of type " + v.getClass());
        }
    }

    private static void writeString(StringBuilder out, String s) {
        out.append('"');
        for (int k = 0; k < s.length(); k++) {
            char c = s.charAt(k);
            switch (c) {
                case '"' -> out.append("\\\"");
                case '\\' -> out.append("\\\\");
                case '\n' -> out.append("\\n");
                case '\r' -> out.append("\\r");
                case '\t' -> out.append("\\t");
                default -> {
                    if (c < 0x20) {
                        out.append(String.format("\\u%04x", (int) c));
                    } else {
                        out.append(c);
                    }
                }
            }
        }
        out.append('"');
    }

    private static final class Parser {
        private final String text;
        private int pos;

        Parser(String text) {
            this.text = text;
        }

        IllegalArgumentException fail(String why) {
            return new IllegalArgumentException("JSON parse error at offset " + pos + ": " + why);
        }

        void skipSpace() {
            while (pos < text.length() && Character.isWhitespace(text.charAt(pos))) {
                pos++;
            }
        }

        char peek() {
            skipSpace();
            if (pos >= text.length()) {
                throw fail("unexpected end");
            }
            return text.charAt(pos);
        }

        boolean take(char c) {
            if (peek() != c) {
                return false;
            }
            pos++;
            return true;
        }

        Json word(String word, Object result) {
            if (!text.startsWith(word, pos)) {
                throw fail("unexpected token");
            }
            pos += word.length();
            return new Json(result);
        }

        Json value() {
            char c = peek();
            return switch (c) {
                case '{' -> object();
                case '[' -> array();
                case '"' -> new Json(string());
                case 't' -> word("true", Boolean.TRUE);
                case 'f' -> word("false", Boolean.FALSE);
                case 'n' -> word("null", null);
                default -> number();
            };
        }

        Json object() {
            Map<String, Json> members = new LinkedHashMap<>();
            pos++;
            if (take('}')) {
                return new Json(members);
            }
            do {
                if (peek() != '"') {
                    throw fail("expected a key");
                }
                String key = string();
                if (!take(':')) {
                    throw fail("expected ':'");
                }
                members.put(key, value());
            } while (take(','));
            if (!take('}')) {
                throw fail("expected '}'");
            }
            return new Json(members);
        }

        Json array() {
            List<Json> items = new ArrayList<>();
            pos++;
            if (take(']')) {
                return new Json(items);
            }
            do {
                items.add(value());
            } while (take(','));
            if (!take(']')) {
                throw fail("expected ']'");
            }
            return new Json(items);
        }

        String string() {
            StringBuilder out = new StringBuilder();
            pos++;
            while (true) {
                if (pos >= text.length()) {
                    throw fail("unterminated string");
                }
                char c = text.charAt(pos++);
                if (c == '"') {
                    return out.toString();
                }
                if (c != '\\') {
                    out.append(c);
                    continue;
                }
                char e = text.charAt(pos++);
                switch (e) {
                    case 'n' -> out.append('\n');
                    case 't' -> out.append('\t');
                    case 'r' -> out.append('\r');
                    case 'b' -> out.append('\b');
                    case 'f' -> out.append('\f');
                    case 'u' -> {
                        out.append((char) Integer.parseInt(text.substring(pos, pos + 4), 16));
                        pos += 4;
                    }
                    default -> out.append(e);
                }
            }
        }

        Json number() {
            int start = pos;
            boolean integral = true;
            while (pos < text.length()) {
                char c = text.charAt(pos);
                if (c == '.' || c == 'e' || c == 'E') {
                    integral = false;
                } else if (!(c == '-' || c == '+' || Character.isDigit(c))) {
                    break;
                }
                pos++;
            }
            String token = text.substring(start, pos);
            try {
                if (integral) {
                    return new Json(Long.parseLong(token));
                }
                return new Json(Double.parseDouble(token));
            } catch (NumberFormatException e) {
                throw fail("bad number");
            }
        }
    }
}
