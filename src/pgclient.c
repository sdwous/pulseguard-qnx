/*
 * pgclient.c - Command-line companion for PulseGuard.
 *
 *   pgclient run NAME PERIOD_MS MAX_MISSES [--kill]
 *       Register as NAME and kick at half the period until Ctrl-C.
 *       This is what a real supervised task does; run two of them in
 *       two shells, then `kill -STOP` one of them and watch the other
 *       shell's `cat /dev/pulseguard` output.
 *
 *   pgclient status
 *       Print the status table (same as `cat /dev/pulseguard`).
 *
 *   pgclient arm NAME PERIOD_MS MAX_MISSES [--kill]
 *   pgclient kick NAME
 *   pgclient disarm NAME
 *       Shell-side control through write() commands, no C client needed:
 *       `echo "arm pump 500 3" > /dev/pulseguard` does the same thing.
 *
 * SPDX-License-Identifier: MIT
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>

#include "pgclient.h"

static volatile sig_atomic_t stop_flag;

static void on_signal(int sig)
{
    (void)sig;
    stop_flag = 1;
}

static void sleep_ms(long ms)
{
    struct timespec ts;
    ts.tv_sec  = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

static int cmd_run(const char *name, uint32_t period_ms,
                   uint32_t max_misses, uint32_t action)
{
    pg_client_t c;
    uint32_t    n = 0;
    long        interval;

    if (pg_open(&c, name) != 0) {
        perror("pgclient: pg_open (is pulseguard running?)");
        return 1;
    }
    if (pg_register(&c, period_ms, max_misses, action, NULL) != 0) {
        perror("pgclient: pg_register");
        return 1;
    }
    printf("pgclient: '%s' registered (period %u ms, max misses %u, "
           "action %s) - kicking, Ctrl-C to stop\n",
           name, period_ms, max_misses,
           action == PG_ACTION_KILL ? "kill" : "notify");
    fflush(stdout);

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    interval = period_ms / 2;
    if (interval < 10)
        interval = 10;
    while (!stop_flag) {
        if (pg_kick(&c) != 0) {
            perror("pgclient: pg_kick");
            break;
        }
        n++;
        if (n % 10 == 0)
            printf("pgclient: '%s' kick #%u (state %u)\n",
                   name, n, c.last_state);
        sleep_ms(interval);
    }
    pg_unregister(&c);
    pg_close(&c);
    printf("pgclient: '%s' unregistered after %u kicks\n", name, n);
    return 0;
}

static int cmd_status(void)
{
    static char buf[16384];
    int         n = pg_read_status(buf, (int)sizeof(buf));

    if (n < 0) {
        perror("pgclient: pg_read_status");
        return 1;
    }
    fputs(buf, stdout);
    return 0;
}

static int cmd_shell(const char *line)
{
    int fd, len;

    fd = open(PG_PATH, O_WRONLY);
    if (fd == -1) {
        perror("pgclient: open for write");
        return 1;
    }
    len = (int)strlen(line);
    if (write(fd, line, len) != len) {
        perror("pgclient: write");
        close(fd);
        return 1;
    }
    close(fd);
    printf("pgclient: sent '%s' - see `cat %s` for the result\n",
           line, PG_PATH);
    return 0;
}

static void usage(const char *prog)
{
    printf("usage:\n"
           "  %s run NAME PERIOD_MS MAX_MISSES [--kill]\n"
           "  %s status\n"
           "  %s arm NAME PERIOD_MS MAX_MISSES [--kill]\n"
           "  %s kick NAME\n"
           "  %s disarm NAME\n",
           prog, prog, prog, prog, prog);
}

int main(int argc, char **argv)
{
    if (argc >= 2 && strcmp(argv[1], "run") == 0 && argc >= 5) {
        uint32_t action = (argc >= 6 && strcmp(argv[5], "--kill") == 0)
                          ? PG_ACTION_KILL : PG_ACTION_NOTIFY;
        return cmd_run(argv[2], (uint32_t)strtoul(argv[3], NULL, 0),
                       (uint32_t)strtoul(argv[4], NULL, 0), action);
    }
    if (argc >= 2 && strcmp(argv[1], "status") == 0)
        return cmd_status();
    if (argc >= 2 && strcmp(argv[1], "arm") == 0 && argc >= 5) {
        char line[128];
        snprintf(line, sizeof(line), "arm %s %s %s %s\n",
                 argv[2], argv[3], argv[4],
                 (argc >= 6 && strcmp(argv[5], "--kill") == 0)
                 ? "kill" : "notify");
        return cmd_shell(line);
    }
    if (argc >= 3 && strcmp(argv[1], "kick") == 0) {
        char line[128];
        snprintf(line, sizeof(line), "kick %s\n", argv[2]);
        return cmd_shell(line);
    }
    if (argc >= 3 && strcmp(argv[1], "disarm") == 0) {
        char line[128];
        snprintf(line, sizeof(line), "disarm %s\n", argv[2]);
        return cmd_shell(line);
    }
    usage(argv[0]);
    return 1;
}
