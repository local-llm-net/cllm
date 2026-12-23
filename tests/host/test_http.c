/*
 * Host-side unit tests for the HTTP request parser (src/http.c).
 */

#include <stdio.h>
#include <stddef.h>
#include "network.h"
#include "string.h"

static int passed = 0;
static int failed = 0;

static http_request_t req;

#define EXPECT(name, cond) do { \
    if (cond) { printf("  %-50s PASS\n", name); passed++; } \
    else { printf("  %-50s FAIL\n", name); failed++; } \
} while (0)

static int parse(const char* raw) {
    return http_parse_request(raw, strlen(raw), &req);
}

int main(void) {
    printf("HTTP parser unit tests\n");
    printf("======================\n");

    // Content-Length as the last header (curl's order) must be parsed.
    const char* curl_post =
        "POST /v1/chat/completions HTTP/1.1\r\n"
        "Host: 127.0.0.1:8080\r\n"
        "User-Agent: curl/8.5.0\r\n"
        "Accept: */*\r\n"
        "Content-Type: application/json\r\n"
        "Content-Length: 13\r\n"
        "\r\n"
        "{\"a\":\"hello\"}";
    EXPECT("POST parses", parse(curl_post) == 0);
    EXPECT("method and path", strcmp(req.method, "POST") == 0 &&
                              strcmp(req.path, "/v1/chat/completions") == 0);
    EXPECT("Content-Length as last header", req.content_length == 13);
    EXPECT("Content-Type parsed", strcmp(req.content_type, "application/json") == 0);
    EXPECT("body copied", req.body_length == 13 &&
                          strcmp(req.body, "{\"a\":\"hello\"}") == 0);
    EXPECT("headers copied in full",
           strncmp(req.headers, "Host: 127.0.0.1:8080\r\n", 22) == 0 &&
           strlen(req.headers) == strlen(curl_post) - 13 - 2 -
                                  strlen("POST /v1/chat/completions HTTP/1.1\r\n"));

    // Headers only (body not yet received): Content-Length still known.
    {
        size_t header_len = strlen(curl_post) - 13;
        int rc = http_parse_request(curl_post, header_len, &req);
        EXPECT("headers-only parse reports Content-Length",
               rc == 0 && req.content_length == 13 && req.body_length == 0);
    }

    // Content-Length first (Python urllib's order), body shorter than buffer.
    EXPECT("Content-Length as first header",
           parse("POST /x HTTP/1.1\r\nContent-Length: 2\r\nHost: h\r\n\r\nhiEXTRA") == 0 &&
           req.content_length == 2 && req.body_length == 2 &&
           strcmp(req.body, "hi") == 0);

    // Case-insensitive header names; parameters after ';' are dropped.
    EXPECT("lowercase header names",
           parse("POST /x HTTP/1.1\r\ncontent-type: text/plain; charset=utf-8\r\n"
                 "content-length: 0\r\n\r\n") == 0 &&
           strcmp(req.content_type, "text/plain") == 0 &&
           req.content_length == 0 && req.body_length == 0);

    // Content-Length: 0 is a real length: trailing bytes are not body.
    EXPECT("Content-Length: 0 ignores trailing bytes",
           parse("POST /x HTTP/1.1\r\nContent-Length: 0\r\n\r\nEXTRA") == 0 &&
           req.has_content_length && req.content_length == 0 &&
           req.body_length == 0 && req.body[0] == '\0');

    // Without Content-Length the remaining data is the body.
    EXPECT("no Content-Length uses remaining data",
           parse("POST /x HTTP/1.1\r\nHost: h\r\n\r\nabc") == 0 &&
           !req.has_content_length && req.body_length == 3);

    // A request with no headers at all.
    EXPECT("GET without headers",
           parse("GET /health HTTP/1.1\r\n\r\n") == 0 &&
           strcmp(req.path, "/health") == 0 && req.headers[0] == '\0' &&
           req.body_length == 0);

    // Malformed request lines are rejected.
    EXPECT("missing request line CRLF rejected", parse("GET /health HTTP/1.1") != 0);
    EXPECT("request line without path rejected", parse("GET\r\n\r\n") != 0);

    // http_generate_response never writes past the caller's buffer length.
    {
        static http_response_t resp;
        char out[64];
        memset(&resp, 0, sizeof(resp));
        resp.status_code = 503;  // longest status line
        for (size_t i = 0; i < sizeof(out); i++) out[i] = 'X';
        size_t len = 8;
        int rc = http_generate_response(&resp, out, &len);
        int intact = 1;
        for (size_t i = 8; i < sizeof(out); i++) {
            if (out[i] != 'X') intact = 0;
        }
        EXPECT("status line larger than buffer rejected", rc != 0 && intact);

        len = 0;
        EXPECT("zero-length buffer rejected", http_generate_response(&resp, out, &len) != 0);

        static char big[512];
        len = sizeof(big);
        resp.status_code = 200;
        memcpy(resp.body, "ok", 2);
        resp.body_length = 2;
        rc = http_generate_response(&resp, big, &len);
        EXPECT("normal response still generated",
               rc == 0 && len > 2 && memcmp(big, "HTTP/1.1 200 OK\r\n", 17) == 0 &&
               memcmp(big + len - 2, "ok", 2) == 0);
    }

    printf("======================\n");
    printf("Results: %d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
