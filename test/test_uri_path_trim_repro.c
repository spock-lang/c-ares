/*
 * Standalone regression test for ares_uri_path_normalize() using ARES_BUF_SPLIT_TRIM.
 *
 * Because ares_uri_path_normalize() passes ARES_BUF_SPLIT_TRIM when splitting on '/',
 * percent-encoded leading/trailing ASCII whitespace in URI path segments is silently
 * stripped during normalization:
 *   1. "/a/%20b%20" becomes "/a/b" (corrupting the path and breaking URI roundtrip)
 *   2. "/a/%20/b" drops the whitespace-only segment entirely -> "/a/b"
 *   3. "/secret/%20../public" trims " .." to ".." and pops "secret" -> "/public"
 *      (path-traversal confusion on a non-dot segment!)
 *   4. "/a/%20." trims " ." to "." and drops it + adds trailing slash -> "/a/"
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ares.h"
#include "ares_buf.h"
#include "ares_uri.h"

static int check_case(const char *raw, const char *want_path, const char *want_written) {
    ares_uri_t *u = NULL;
    ares_status_t st = ares_uri_parse(&u, raw);
    if (st != ARES_SUCCESS || !u) {
        fprintf(stderr, "FAIL parse %s (st=%d)\n", raw, (int)st);
        return 1;
    }
    int err = 0;
    const char *got_path = ares_uri_get_path(u);
    if (!got_path || strcmp(got_path, want_path) != 0) {
        fprintf(stderr, "FAIL path for %s: got=[%s] want=[%s]\n",
                raw, got_path ? got_path : "(null)", want_path);
        err++;
    }
    char *out = NULL;
    st = ares_uri_write(&out, u);
    if (st != ARES_SUCCESS || !out || strcmp(out, want_written) != 0) {
        fprintf(stderr, "FAIL write for %s: got=[%s] want=[%s]\n",
                raw, out ? out : "(null)", want_written);
        err++;
    }
    ares_free_string(out);
    ares_uri_destroy(u);
    return err;
}

int main(void) {
    int failures = 0;

    /* Cases broken by ARES_BUF_SPLIT_TRIM */
    failures += check_case("https://example.com/a/%20b%20",
                           "/a/ b ", "https://example.com/a/%20b%20");
    failures += check_case("https://example.com/a/%20/b",
                           "/a/ /b", "https://example.com/a/%20/b");
    failures += check_case("https://example.com/secret/%20../public",
                           "/secret/ ../public", "https://example.com/secret/%20../public");
    failures += check_case("https://example.com/a/%20.",
                           "/a/ .", "https://example.com/a/%20.");

    /* Sanity: existing RFC 3986 dot-segment normalization still works */
    failures += check_case("https://example.com/path/.",
                           "/path/", "https://example.com/path/");
    failures += check_case("https://example.com/path/child/..",
                           "/path/", "https://example.com/path/");
    failures += check_case("https://example.com/.././../a//b/c/d/../../",
                           "/a/b/", "https://example.com/a/b/");

    if (failures != 0) {
        fprintf(stderr, "TOTAL FAILURES: %d\n", failures);
        return 1;
    }
    printf("PASS: ares_uri_path_normalize preserves whitespace in path segments\n");
    return 0;
}
