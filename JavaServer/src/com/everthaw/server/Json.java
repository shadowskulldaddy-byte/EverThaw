package com.everthaw.server;

import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * Minimal, dependency-free JSON reader/writer.
 *
 * <p>Supports the full JSON data model used by the Everthaw protocol and the
 * data file: objects, arrays, strings (including all standard escapes and
 * {@code \\uXXXX}), numbers, booleans and null. Objects parse to
 * {@code Map<String,Object>} (insertion-ordered), arrays to {@code List<Object>},
 * integral numbers to {@link Long}, other numbers to {@link Double}.
 *
 * <p>Documented limits: nesting is capped at 32 levels; if an object repeats a
 * key, the last value wins; numbers outside the {@code long}/{@code double}
 * range are rejected; trailing non-whitespace after the top-level value is an
 * error. This is intentionally small, not a general-purpose JSON library.
 */
public final class Json {

    private static final int MAX_DEPTH = 32;

    private Json() {
    }

    /** Thrown for any malformed JSON input. */
    public static final class JsonException extends RuntimeException {
        private static final long serialVersionUID = 1L;

        public JsonException(String message) {
            super(message);
        }
    }

    // ------------------------------------------------------------------ parse

    public static Object parse(String text) {
        if (text == null) {
            throw new JsonException("null input");
        }
        Parser p = new Parser(text);
        p.skipWhitespace();
        Object value = p.parseValue(0);
        p.skipWhitespace();
        if (!p.atEnd()) {
            throw new JsonException("trailing characters at position " + p.pos);
        }
        return value;
    }

    /** Parse and require a top-level object. */
    @SuppressWarnings("unchecked")
    public static Map<String, Object> parseObject(String text) {
        Object value = parse(text);
        if (!(value instanceof Map)) {
            throw new JsonException("top-level value is not an object");
        }
        return (Map<String, Object>) value;
    }

    private static final class Parser {
        private final String s;
        private int pos;

        Parser(String s) {
            this.s = s;
        }

        boolean atEnd() {
            return pos >= s.length();
        }

        void skipWhitespace() {
            while (pos < s.length()) {
                char c = s.charAt(pos);
                if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                    pos++;
                } else {
                    return;
                }
            }
        }

        private char next(String what) {
            if (atEnd()) {
                throw new JsonException("unexpected end of input, expected " + what);
            }
            return s.charAt(pos++);
        }

        private char peek() {
            if (atEnd()) {
                throw new JsonException("unexpected end of input");
            }
            return s.charAt(pos);
        }

        private void expect(char c) {
            char actual = next("'" + c + "'");
            if (actual != c) {
                throw new JsonException("expected '" + c + "' at position " + (pos - 1));
            }
        }

        Object parseValue(int depth) {
            if (depth > MAX_DEPTH) {
                throw new JsonException("nesting deeper than " + MAX_DEPTH + " levels");
            }
            char c = peek();
            switch (c) {
                case '{':
                    return parseObjectValue(depth);
                case '[':
                    return parseArrayValue(depth);
                case '"':
                    return parseString();
                case 't':
                    expectLiteral("true");
                    return Boolean.TRUE;
                case 'f':
                    expectLiteral("false");
                    return Boolean.FALSE;
                case 'n':
                    expectLiteral("null");
                    return null;
                default:
                    if (c == '-' || (c >= '0' && c <= '9')) {
                        return parseNumber();
                    }
                    throw new JsonException("unexpected character '" + c + "' at position " + pos);
            }
        }

        private void expectLiteral(String literal) {
            if (!s.regionMatches(pos, literal, 0, literal.length())) {
                throw new JsonException("expected " + literal + " at position " + pos);
            }
            pos += literal.length();
        }

        private Map<String, Object> parseObjectValue(int depth) {
            expect('{');
            Map<String, Object> map = new LinkedHashMap<>();
            skipWhitespace();
            if (!atEnd() && s.charAt(pos) == '}') {
                pos++;
                return map;
            }
            while (true) {
                skipWhitespace();
                if (peek() != '"') {
                    throw new JsonException("object key must be a string at position " + pos);
                }
                String key = parseString();
                skipWhitespace();
                expect(':');
                skipWhitespace();
                map.put(key, parseValue(depth + 1)); // duplicate key: last wins
                skipWhitespace();
                char c = next("',' or '}'");
                if (c == '}') {
                    return map;
                }
                if (c != ',') {
                    throw new JsonException("expected ',' or '}' at position " + (pos - 1));
                }
            }
        }

        private List<Object> parseArrayValue(int depth) {
            expect('[');
            List<Object> list = new ArrayList<>();
            skipWhitespace();
            if (!atEnd() && s.charAt(pos) == ']') {
                pos++;
                return list;
            }
            while (true) {
                skipWhitespace();
                list.add(parseValue(depth + 1));
                skipWhitespace();
                char c = next("',' or ']'");
                if (c == ']') {
                    return list;
                }
                if (c != ',') {
                    throw new JsonException("expected ',' or ']' at position " + (pos - 1));
                }
            }
        }

        private String parseString() {
            expect('"');
            StringBuilder out = new StringBuilder();
            while (true) {
                if (atEnd()) {
                    throw new JsonException("unterminated string");
                }
                char c = s.charAt(pos++);
                if (c == '"') {
                    return out.toString();
                }
                if (c < 0x20) {
                    throw new JsonException("unescaped control character in string");
                }
                if (c != '\\') {
                    out.append(c);
                    continue;
                }
                char esc = next("an escape character");
                switch (esc) {
                    case '"': out.append('"'); break;
                    case '\\': out.append('\\'); break;
                    case '/': out.append('/'); break;
                    case 'b': out.append('\b'); break;
                    case 'f': out.append('\f'); break;
                    case 'n': out.append('\n'); break;
                    case 'r': out.append('\r'); break;
                    case 't': out.append('\t'); break;
                    case 'u': {
                        if (pos + 4 > s.length()) {
                            throw new JsonException("truncated \\u escape");
                        }
                        String hex = s.substring(pos, pos + 4);
                        pos += 4;
                        try {
                            // Appending UTF-16 code units also reassembles
                            // surrogate pairs written as two \\u escapes.
                            out.append((char) Integer.parseInt(hex, 16));
                        } catch (NumberFormatException e) {
                            throw new JsonException("invalid \\u escape: " + hex);
                        }
                        break;
                    }
                    default:
                        throw new JsonException("invalid escape '\\" + esc + "'");
                }
            }
        }

        private Number parseNumber() {
            int start = pos;
            if (!atEnd() && s.charAt(pos) == '-') {
                pos++;
            }
            if (atEnd() || !Character.isDigit(s.charAt(pos))) {
                throw new JsonException("invalid number at position " + start);
            }
            if (s.charAt(pos) == '0') {
                pos++; // JSON forbids leading zeros; a following digit errors later
            } else {
                while (!atEnd() && Character.isDigit(s.charAt(pos))) {
                    pos++;
                }
            }
            boolean integral = true;
            if (!atEnd() && s.charAt(pos) == '.') {
                integral = false;
                pos++;
                if (atEnd() || !Character.isDigit(s.charAt(pos))) {
                    throw new JsonException("invalid fraction at position " + start);
                }
                while (!atEnd() && Character.isDigit(s.charAt(pos))) {
                    pos++;
                }
            }
            if (!atEnd() && (s.charAt(pos) == 'e' || s.charAt(pos) == 'E')) {
                integral = false;
                pos++;
                if (!atEnd() && (s.charAt(pos) == '+' || s.charAt(pos) == '-')) {
                    pos++;
                }
                if (atEnd() || !Character.isDigit(s.charAt(pos))) {
                    throw new JsonException("invalid exponent at position " + start);
                }
                while (!atEnd() && Character.isDigit(s.charAt(pos))) {
                    pos++;
                }
            }
            String token = s.substring(start, pos);
            try {
                if (integral) {
                    return Long.parseLong(token);
                }
                double d = Double.parseDouble(token);
                if (!Double.isFinite(d)) {
                    throw new JsonException("number out of range: " + token);
                }
                return d;
            } catch (NumberFormatException e) {
                throw new JsonException("number out of range: " + token);
            }
        }
    }

    // -------------------------------------------------------------- stringify

    public static String stringify(Object value) {
        StringBuilder out = new StringBuilder();
        write(value, out);
        return out.toString();
    }

    private static void write(Object value, StringBuilder out) {
        if (value == null) {
            out.append("null");
        } else if (value instanceof String str) {
            writeString(str, out);
        } else if (value instanceof Boolean || value instanceof Integer
                || value instanceof Long || value instanceof Short || value instanceof Byte) {
            out.append(value);
        } else if (value instanceof Double || value instanceof Float) {
            double d = ((Number) value).doubleValue();
            if (!Double.isFinite(d)) {
                throw new JsonException("cannot write non-finite number");
            }
            out.append(value);
        } else if (value instanceof Map<?, ?> map) {
            out.append('{');
            boolean first = true;
            for (Map.Entry<?, ?> e : map.entrySet()) {
                if (!first) {
                    out.append(',');
                }
                first = false;
                writeString(String.valueOf(e.getKey()), out);
                out.append(':');
                write(e.getValue(), out);
            }
            out.append('}');
        } else if (value instanceof List<?> list) {
            out.append('[');
            boolean first = true;
            for (Object item : list) {
                if (!first) {
                    out.append(',');
                }
                first = false;
                write(item, out);
            }
            out.append(']');
        } else {
            throw new JsonException("unsupported type: " + value.getClass().getName());
        }
    }

    private static void writeString(String str, StringBuilder out) {
        out.append('"');
        for (int i = 0; i < str.length(); i++) {
            char c = str.charAt(i);
            switch (c) {
                case '"': out.append("\\\""); break;
                case '\\': out.append("\\\\"); break;
                case '\b': out.append("\\b"); break;
                case '\f': out.append("\\f"); break;
                case '\n': out.append("\\n"); break;
                case '\r': out.append("\\r"); break;
                case '\t': out.append("\\t"); break;
                default:
                    if (c < 0x20) {
                        out.append(String.format("\\u%04x", (int) c));
                    } else {
                        out.append(c); // non-ASCII goes out as UTF-8 on the wire
                    }
            }
        }
        out.append('"');
    }

    // ---------------------------------------------------------------- helpers

    /** A new insertion-ordered object. */
    public static Map<String, Object> obj() {
        return new LinkedHashMap<>();
    }

    /** String field, or null if absent / not a string. */
    public static String str(Map<String, Object> map, String key) {
        Object v = map.get(key);
        return v instanceof String ? (String) v : null;
    }
}
