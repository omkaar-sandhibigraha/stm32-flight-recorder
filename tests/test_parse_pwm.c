/* Standalone host PC unit tests for parse_pwm() from the earlier CLI/PWM
 * milestone (commit 75ff8f3; not used in the final v1 logging firmware).
 *
 * Build & run from repo root:
 *   gcc -Wall -Wextra -Wshadow -Wconversion -fsanitize=address,undefined \
 *       tests/test_parse_pwm.c -o tests/test_parse_pwm && ./tests/test_parse_pwm
 */
#include <assert.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Strictly parses "pwm <0-100>" using strtol(); returns 0 on success, < 0 on error */
int parse_pwm(const char *s, int *out)
{
    if (s == NULL || out == NULL) return -1;
    if (strncmp(s, "pwm ", 4) != 0) return -2;

    const char *num = s + 4;
    if (*num == '\0' || *num == ' ' || *num == '\t') return -3;

    char *end = NULL;
    errno = 0;
    long val = strtol(num, &end, 10);

    if (end == num) return -4;           /* No digits */
    if (*end != '\0') return -5;         /* Trailing junk ("1e3", "5x") */
    if (errno == ERANGE) return -6;      /* Overflow (999999999999) */
    if (val < 0 || val > 100) return -7; /* Out of range (-5) */

    *out = (int)val;
    return 0;
}

int main(void)
{
    int out = -1;

    /* Valid boundary and mid-range inputs */
    assert(parse_pwm("pwm 0", &out) == 0 && out == 0);
    assert(parse_pwm("pwm 50", &out) == 0 && out == 50);
    assert(parse_pwm("pwm 100", &out) == 0 && out == 100);

    /* Invalid / malformed / overflow inputs */
    assert(parse_pwm("pwm", &out) != 0);
    assert(parse_pwm("pwm 1e3", &out) != 0);
    assert(parse_pwm("pwm -5", &out) != 0);
    assert(parse_pwm("pwm 999999999999", &out) != 0);
    assert(parse_pwm("pwm 5x", &out) != 0);
    assert(parse_pwm("", &out) != 0);

    /* Oversized input line (300 chars + null terminator) */
    char long_line[301];
    memset(long_line, 'a', 300);
    long_line[300] = '\0';
    assert(parse_pwm(long_line, &out) != 0);

    printf("All parse_pwm tests PASSED!\n");
    return 0;
}
