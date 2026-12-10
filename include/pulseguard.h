/*
 * pulseguard.h - Wire protocol between PulseGuard clients and the
 *                /dev/pulseguard resource manager (QNX 8.0).
 *
 * Clients talk to the resource manager with out-of-band _IO_MSG messages
 * (see the QNX Neutrino Resource Manager Guide, "Handling out-of-band
 * (_IO_MSG) messages").  Every message starts with a struct _io_msg header
 * whose mgrid field carries PG_MGRID so the server can reject messages
 * that are not meant for it.
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef PULSEGUARD_H
#define PULSEGUARD_H

#include <stdint.h>
#include <sys/iomsg.h> /* struct _io_msg, _IO_MSG */
#include <sys/iomgr.h> /* _IOMGR_PRIVATE_BASE     */

#define PG_PATH     "/dev/pulseguard"
#define PG_MGRID    (_IOMGR_PRIVATE_BASE + 0x50) /* 'PG' */
#define PG_NAME_MAX 32

/* _IO_MSG subtypes */
enum {
    PG_SUBTYPE_REGISTER   = 1,
    PG_SUBTYPE_KICK       = 2,
    PG_SUBTYPE_UNREGISTER = 3,
    PG_SUBTYPE_GETSTATS   = 4
};

/* What the watchdog does when a client exhausts its missed deadlines. */
enum {
    PG_ACTION_NOTIFY = 0, /* pulse the supervisor, leave the client alone */
    PG_ACTION_KILL   = 1  /* pulse the supervisor, then SIGKILL the client */
};

/* Client health states, also shown in the /dev/pulseguard status table. */
enum {
    PG_STATE_OK     = 0,
    PG_STATE_WARN   = 1, /* at least one deadline missed, still recoverable */
    PG_STATE_FAILED = 2  /* missed more than max_misses deadlines          */
};

/*
 * REGISTER: claim a watchdog slot.
 *
 * The server binds the slot to the pid of the process that sends this
 * message and watches it with CLOCK_MONOTONIC deadlines.  If
 * notify_pid > 0, the server ConnectAttach()es to that (pid, chid) pair
 * and delivers a pulse with the given code/value when the client fails,
 * so a supervisor process can react without polling.
 */
typedef struct {
    struct _io_msg hdr;
    char     name[PG_NAME_MAX]; /* human-readable client name, e.g. "rover" */
    uint32_t period_ms;         /* kick at least once every period_ms      */
    uint32_t max_misses;        /* tolerated consecutive missed deadlines  */
    uint32_t action;            /* PG_ACTION_NOTIFY or PG_ACTION_KILL      */
    int32_t  notify_pid;        /* supervisor pid, or 0 for no pulse       */
    int32_t  notify_chid;       /* supervisor channel id                   */
    int32_t  notify_code;       /* pulse code to deliver on failure        */
    int32_t  notify_value;      /* pulse value to deliver on failure       */
    int32_t  notify_priority;   /* pulse priority (<= 0 means default 10)  */
} pg_register_msg_t;

typedef struct {
    int32_t  status; /* 0 on success, errno otherwise */
    uint32_t token;  /* slot token, needed for KICK / UNREGISTER */
} pg_register_reply_t;

/* KICK: "I am still alive" heartbeat for a registered slot. */
typedef struct {
    struct _io_msg hdr;
    uint32_t token;
} pg_kick_msg_t;

typedef struct {
    int32_t  status;
    uint32_t kicks;  /* total kicks accepted for this slot */
    uint32_t misses; /* current consecutive missed deadlines */
    uint32_t state;  /* PG_STATE_* */
} pg_kick_reply_t;

/* UNREGISTER: give the slot back early (clean shutdown). */
typedef struct {
    struct _io_msg hdr;
    uint32_t token;
} pg_unregister_msg_t;

typedef struct {
    int32_t status;
} pg_unregister_reply_t;

/* GETSTATS: global counters, also visible in the status table. */
typedef struct {
    struct _io_msg hdr;
} pg_stats_msg_t;

typedef struct {
    int32_t  status;
    uint32_t active_clients;
    uint32_t total_registrations;
    uint32_t total_kicks;
    uint32_t total_failures;
    uint32_t total_kills;
} pg_stats_reply_t;

#endif /* PULSEGUARD_H */
