/*
 * pgclient.h - Tiny client library for the PulseGuard watchdog.
 *
 * A supervised process typically does:
 *
 *     pg_client_t wd;
 *     pg_open(&wd, "motor-controller");
 *     pg_register(&wd, 150, 3, PG_ACTION_KILL, &notify);  // kick every <150 ms
 *     while (working) { ...; pg_kick(&wd); }
 *     pg_unregister(&wd);
 *     pg_close(&wd);
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef PGCLIENT_H
#define PGCLIENT_H

#include <stdint.h>
#include "pulseguard.h"

/* Supervisor notification target, copied into the REGISTER message. */
typedef struct {
    int32_t pid;      /* supervisor process id (usually the parent) */
    int32_t chid;     /* channel the supervisor receives pulses on  */
    int32_t code;     /* pulse code to deliver on failure           */
    int32_t value;    /* pulse value (e.g. an index identifying us) */
    int32_t priority; /* pulse priority, <= 0 for the default (10)  */
} pg_notify_t;

typedef struct {
    int      fd;                 /* open fd on /dev/pulseguard      */
    uint32_t token;              /* slot token from REGISTER        */
    char     name[PG_NAME_MAX];  /* our registered name             */
    uint32_t last_kicks;         /* counters from the last KICK reply */
    uint32_t last_misses;
    uint32_t last_state;         /* PG_STATE_* from the last KICK reply */
} pg_client_t;

/* Open a connection to the watchdog. Returns 0 or -1 (errno set). */
int pg_open(pg_client_t *c, const char *name);

/*
 * Register a watchdog slot. period_ms is the maximum allowed time between
 * kicks; after more than max_misses consecutive missed deadlines the slot
 * is FAILED and action is taken. notify may be NULL.
 * Returns 0 or -1 (errno set).
 */
int pg_register(pg_client_t *c, uint32_t period_ms, uint32_t max_misses,
                uint32_t action, const pg_notify_t *notify);

/* Heartbeat. Returns 0 or -1 (errno set); counters land in c->last_*. */
int pg_kick(pg_client_t *c);

/* Give the slot back early. Returns 0 or -1 (errno set). */
int pg_unregister(pg_client_t *c);

/* Close the connection (does not unregister; use pg_unregister first). */
void pg_close(pg_client_t *c);

/*
 * Read the human-readable status table (same text `cat /dev/pulseguard`
 * shows) into buf. Returns the number of bytes read or -1.
 */
int pg_read_status(char *buf, int buf_len);

/* Fetch the global counters. Returns 0 or -1 (errno set). */
int pg_get_stats(pg_stats_reply_t *out);

#endif /* PGCLIENT_H */
