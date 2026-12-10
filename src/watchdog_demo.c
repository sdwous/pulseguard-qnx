/*
 * watchdog_demo.c - Self-contained PulseGuard demonstration.
 *
 * One parent process plays the supervisor; it forks two children:
 *
 *   rover - a healthy worker.  Registers with a 250 ms period and kicks
 *           every 125 ms, 40 times, then unregisters cleanly.
 *   motor - a faulty worker.  Registers with a 150 ms period and the
 *           KILL policy, kicks 12 times, then hangs forever (simulating
 *           a wedged control loop).
 *
 * PulseGuard notices the missed deadlines (~0.6 s after the hang), marks
 * the motor FAILED, pulses the supervisor channel, and SIGKILLs the
 * motor.  The supervisor prints the alert and the kill, waits for the
 * rover to finish, and exits.  Total runtime: about 5 seconds.
 *
 * Run pulseguard first:
 *     pulseguard &
 *     watchdog_demo
 *     cat /dev/pulseguard
 *
 * SPDX-License-Identifier: MIT
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/neutrino.h>

#include "pgclient.h"

#define DEMO_PULSE_ALERT 42
#define DEMO_PULSE_TICK  43

static uint64_t start_ns;

static uint64_t now_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static void say(const char *who, const char *fmt, ...)
{
    va_list ap;
    double  t = (double)(now_ns() - start_ns) / 1e9;

    printf("[%7.3f] %-6s ", t, who);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
    fflush(stdout);
}

static void sleep_ms(long ms)
{
    struct timespec ts;
    ts.tv_sec  = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

static void child_rover(int chid)
{
    pg_client_t c;
    pg_notify_t ntf;
    int         i;

    if (pg_open(&c, "rover") != 0) {
        perror("rover: pg_open");
        _exit(1);
    }
    memset(&ntf, 0, sizeof(ntf));
    ntf.pid      = getppid();
    ntf.chid     = chid;
    ntf.code     = DEMO_PULSE_ALERT;
    ntf.value    = 1; /* 1 = rover */
    ntf.priority = 10;
    if (pg_register(&c, 250, 3, PG_ACTION_NOTIFY, &ntf) != 0) {
        perror("rover: pg_register");
        _exit(1);
    }
    say("rover", "registered (period 250 ms, policy notify)");
    for (i = 1; i <= 40; i++) {
        if (pg_kick(&c) != 0) {
            perror("rover: pg_kick");
            break;
        }
        if (i % 10 == 0)
            say("rover", "kick #%d ok", i);
        sleep_ms(125);
    }
    pg_unregister(&c);
    pg_close(&c);
    say("rover", "all kicks done, unregistered cleanly");
}

static void child_motor(int chid)
{
    pg_client_t c;
    pg_notify_t ntf;
    int         i;

    if (pg_open(&c, "motor") != 0) {
        perror("motor: pg_open");
        _exit(1);
    }
    memset(&ntf, 0, sizeof(ntf));
    ntf.pid      = getppid();
    ntf.chid     = chid;
    ntf.code     = DEMO_PULSE_ALERT;
    ntf.value    = 2; /* 2 = motor */
    ntf.priority = 10;
    if (pg_register(&c, 150, 3, PG_ACTION_KILL, &ntf) != 0) {
        perror("motor: pg_register");
        _exit(1);
    }
    say("motor", "registered (period 150 ms, policy KILL)");
    for (i = 1; i <= 12; i++) {
        if (pg_kick(&c) != 0) {
            perror("motor: pg_kick");
            break;
        }
        sleep_ms(75);
    }
    say("motor", "SIMULATING A HANG: no more kicks, process stays alive");
    for (;;)
        pause();
}

int main(void)
{
    int             chid, coid, alive_rover = 1, alive_motor = 1;
    timer_t         timerid;
    struct sigevent ev;
    struct itimerspec it;
    pid_t           rover, motor;

    start_ns = now_ns();

    chid = ChannelCreate(0);
    if (chid == -1) {
        perror("ChannelCreate");
        return 1;
    }

    /* Periodic wake-up so the supervisor can reap children. */
    coid = ConnectAttach(0, 0, chid, _NTO_SIDE_CHANNEL, 0);
    SIGEV_PULSE_INIT(&ev, coid, 10, DEMO_PULSE_TICK, 0);
    if (timer_create(CLOCK_MONOTONIC, &ev, &timerid) == 0) {
        memset(&it, 0, sizeof(it));
        it.it_value.tv_nsec    = 200L * 1000L * 1000L;
        it.it_interval.tv_nsec = 200L * 1000L * 1000L;
        timer_settime(timerid, 0, &it, NULL);
    }

    printf("=== PulseGuard demo: one healthy worker, one wedged worker ===\n");
    fflush(stdout);

    rover = fork();
    if (rover == 0) {
        child_rover(chid);
        _exit(0);
    }
    motor = fork();
    if (motor == 0) {
        child_motor(chid);
        _exit(0);
    }
    if (rover == -1 || motor == -1) {
        perror("fork");
        return 1;
    }
    say("demo", "supervisor watching (rover pid %d, motor pid %d)",
        (int)rover, (int)motor);

    while (alive_rover || alive_motor) {
        struct _pulse pulse;
        int           rcvid, status;
        pid_t         p;

        rcvid = MsgReceive(chid, &pulse, sizeof(pulse), NULL);
        if (rcvid == -1) {
            if (errno == EINTR)
                continue;
            break;
        }
        if (rcvid == 0 && pulse.code == DEMO_PULSE_ALERT) {
            say("demo", "*** ALERT pulse from PulseGuard: client #%d "
                "FAILED ***", pulse.value.sival_int);
        }
        while ((p = waitpid(-1, &status, WNOHANG)) > 0) {
            if (p == rover) {
                alive_rover = 0;
                say("demo", "rover exited normally (status %d)",
                    WIFEXITED(status) ? WEXITSTATUS(status) : -1);
            } else if (p == motor) {
                alive_motor = 0;
                if (WIFSIGNALED(status))
                    say("demo", "motor TERMINATED by signal %d "
                        "(watchdog kill)", WTERMSIG(status));
                else
                    say("demo", "motor exited (status %d)",
                        WIFEXITED(status) ? WEXITSTATUS(status) : -1);
            }
        }
    }

    say("demo", "demo complete - now run: cat /dev/pulseguard");
    return 0;
}
