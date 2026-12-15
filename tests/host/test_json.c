/*
 * Host-side unit tests for the JSON parser and writer (src/json.c).
 */

#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include <stdbool.h>
#include "json.h"

static int passed = 0;
static int failed = 0;

#define EXPECT(name, cond) do { \
    if (cond) { printf("  %-50s PASS\n", name); passed++; } \
    else { printf("  %-50s FAIL\n", name); failed++; } \
} while (0)

int main(void) {
    printf("JSON parser/writer unit tests\n");
    printf("==============================\n");

    /* ---------- Parser: basic tokens ---------- */
    {
        const char* input = "{\"a\":1}";
        json_parser_t p;
        json_parser_init(&p, input, strlen(input));

        EXPECT("next token is LBRACE", json_next_token(&p) == JSON_TOK_LBRACE);
        EXPECT("next token is STRING", json_next_token(&p) == JSON_TOK_STRING);
        EXPECT("string value is a", strcmp(p.string_buf, "a") == 0);
        EXPECT("next token is COLON", json_next_token(&p) == JSON_TOK_COLON);
        EXPECT("next token is NUMBER", json_next_token(&p) == JSON_TOK_NUMBER);
        EXPECT("number value is 1", p.number_value == 1.0);
        EXPECT("next token is RBRACE", json_next_token(&p) == JSON_TOK_RBRACE);
        EXPECT("next token is EOF", json_next_token(&p) == JSON_TOK_EOF);
    }

    /* ---------- Parser: true / false / null ---------- */
    {
        const char* input = "[true, false, null]";
        json_parser_t p;
        json_parser_init(&p, input, strlen(input));

        EXPECT("array start", json_next_token(&p) == JSON_TOK_LBRACKET);
        EXPECT("true token", json_next_token(&p) == JSON_TOK_TRUE);
        EXPECT("comma after true", json_next_token(&p) == JSON_TOK_COMMA);
        EXPECT("false token", json_next_token(&p) == JSON_TOK_FALSE);
        EXPECT("comma after false", json_next_token(&p) == JSON_TOK_COMMA);
        EXPECT("null token", json_next_token(&p) == JSON_TOK_NULL);
        EXPECT("array end", json_next_token(&p) == JSON_TOK_RBRACKET);
    }

    /* ---------- Parser: string escapes ---------- */
    {
        const char* input = "\"hello\\\"world\\n\"";
        json_parser_t p;
        json_parser_init(&p, input, strlen(input));

        EXPECT("escaped string token", json_next_token(&p) == JSON_TOK_STRING);
        EXPECT("escaped string content", strcmp(p.string_buf, "hello\"world\n") == 0);
    }

    /* ---------- Parser: numbers ---------- */
    {
        const char* input = "[-42, 3.14, 1e3]";
        json_parser_t p;
        json_parser_init(&p, input, strlen(input));

        json_next_token(&p); /* [ */
        EXPECT("negative int token", json_next_token(&p) == JSON_TOK_NUMBER);
        EXPECT("negative int value", p.number_value == -42.0);

        json_next_token(&p); /* , */
        EXPECT("float token", json_next_token(&p) == JSON_TOK_NUMBER);
        EXPECT("float approx", p.number_value > 3.13 && p.number_value < 3.15);

        json_next_token(&p); /* , */
        EXPECT("scientific token", json_next_token(&p) == JSON_TOK_NUMBER);
        EXPECT("scientific value", p.number_value == 1000.0);
    }

    /* ---------- Parser: json_parse helpers ---------- */
    {
        const char* input = "{\"name\":\"cllm\",\"n\":7,\"ok\":true}";
        json_parser_t p;
        char buf[64];
        int n = 0;
        bool ok = false;

        json_parser_init(&p, input, strlen(input));
        json_next_token(&p); /* { */

        EXPECT("key name", json_next_token(&p) == JSON_TOK_STRING);
        EXPECT("expect colon", json_expect(&p, JSON_TOK_COLON) == 0);
        EXPECT("parse string", json_parse_string(&p, buf, sizeof(buf)) == 0);
        EXPECT("string is cllm", strcmp(buf, "cllm") == 0);

        EXPECT("key n", json_next_token(&p) == JSON_TOK_STRING); /* skip comma already consumed? */
        /* After parse_string, current is COMMA; consume it */
        if (p.current == JSON_TOK_COMMA) json_next_token(&p);
        EXPECT("key n string", p.current == JSON_TOK_STRING);
        EXPECT("expect colon n", json_expect(&p, JSON_TOK_COLON) == 0);
        EXPECT("parse int", json_parse_int(&p, &n) == 0);
        EXPECT("int is 7", n == 7);

        if (p.current == JSON_TOK_COMMA) json_next_token(&p);
        EXPECT("key ok", p.current == JSON_TOK_STRING);
        EXPECT("expect colon ok", json_expect(&p, JSON_TOK_COLON) == 0);
        EXPECT("parse bool", json_parse_bool(&p, &ok) == 0);
        EXPECT("bool is true", ok == true);
    }

    /* ---------- Parser: json_skip_value ---------- */
    {
        const char* input = "{\"skip\":{\"x\":1,\"y\":[2,3]},\"keep\":42}";
        json_parser_t p;
        int keep = 0;

        json_parser_init(&p, input, strlen(input));
        json_next_token(&p); /* { */
        json_next_token(&p); /* "skip" */
        json_expect(&p, JSON_TOK_COLON);
        EXPECT("skip nested object", json_skip_value(&p) == 0);

        if (p.current == JSON_TOK_COMMA) json_next_token(&p);
        EXPECT("keep key present", p.current == JSON_TOK_STRING);
        json_expect(&p, JSON_TOK_COLON);
        EXPECT("parse keep int", json_parse_int(&p, &keep) == 0);
        EXPECT("keep is 42", keep == 42);
    }

    /* ---------- Parser: error cases ---------- */
    {
        const char* input = "\"unterminated";
        json_parser_t p;
        json_parser_init(&p, input, strlen(input));
        EXPECT("unterminated string is error", json_next_token(&p) == JSON_TOK_ERROR);
    }

    /* ---------- Writer: simple object ---------- */
    {
        char buf[256];
        json_writer_t w;
        json_writer_init(&w, buf, sizeof(buf));

        EXPECT("object start", json_write_object_start(&w) == 0);
        EXPECT("kv string", json_write_kv_string(&w, "msg", "hello") == 0);
        EXPECT("kv int", json_write_kv_int(&w, "n", 42) == 0);
        EXPECT("kv bool", json_write_kv_bool(&w, "ok", true) == 0);
        EXPECT("kv null", json_write_kv_null(&w, "extra") == 0);
        EXPECT("object end", json_write_object_end(&w) == 0);

        EXPECT("writer output contains msg", strstr(buf, "\"msg\":\"hello\"") != NULL);
        EXPECT("writer output contains n", strstr(buf, "\"n\":42") != NULL);
        EXPECT("writer output contains ok", strstr(buf, "\"ok\":true") != NULL);
        EXPECT("writer output contains null", strstr(buf, "\"extra\":null") != NULL);
        EXPECT("writer length > 0", json_writer_length(&w) > 0);
    }

    /* ---------- Writer: array ---------- */
    {
        char buf[128];
        json_writer_t w;
        int arr[] = {1, 2, 3};
        json_writer_init(&w, buf, sizeof(buf));

        EXPECT("int array write", json_write_int_array(&w, arr, 3) == 0);
        EXPECT("array content", strcmp(buf, "[1,2,3]") == 0);
    }

    /* ---------- Writer: string escaping ---------- */
    {
        char buf[128];
        json_writer_t w;
        json_writer_init(&w, buf, sizeof(buf));

        EXPECT("write escaped string", json_write_string(&w, "a\"b\\c\nd") == 0);
        EXPECT("escaped quotes", strstr(buf, "\\\"") != NULL);
        EXPECT("escaped backslash", strstr(buf, "\\\\") != NULL);
        EXPECT("escaped newline", strstr(buf, "\\n") != NULL);
    }

    /* ---------- Writer: nested object ---------- */
    {
        char buf[256];
        json_writer_t w;
        json_writer_init(&w, buf, sizeof(buf));

        json_write_object_start(&w);
        json_write_key(&w, "outer");
        json_write_object_start(&w);
        json_write_kv_int(&w, "inner", 1);
        json_write_object_end(&w);
        json_write_object_end(&w);

        EXPECT("nested object output", strstr(buf, "\"outer\":{\"inner\":1}") != NULL);
    }

    /* ---------- Writer: buffer overflow protection ---------- */
    {
        char tiny[8];
        json_writer_t w;
        json_writer_init(&w, tiny, sizeof(tiny));

        /* Writing a long string into a tiny buffer should fail safely */
        int rc = json_write_string(&w, "this is way too long for eight bytes");
        EXPECT("overflow returns error", rc != 0);
    }

    printf("==============================\n");
    printf("Results: %d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}