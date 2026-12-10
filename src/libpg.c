/*
 * libpg.c - Client library for the PulseGuard watchdog (QNX 8.0).
 *
 * SPDX-License-Identifier: MIT
 */
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include <sys/neutrino.h>

#include "pgclient.h"

static void fill_hdr(struct _io_msg *hdr, uint16_t subtype)
{
    memset(hdr, 0, sizeof(*hdr));
    hdr->type    = _IO_MSG;
    hdr->mgrid   = PG_MGRID;
    hdr->subtype = subtype;
}

int pg_open(pg_client_t *c, const char *name)
{
    memset(c, 0, sizeof(*c));
    c->fd = open(PG_PATH, O_RDWR);
    if (c->fd == -1)
        return -1;
    if (name != NULL) {
        strncpy(c->name, name, PG_NAME_MAX - 1);
        c->name[PG_NAME_MAX - 1] = '\0';
    }
    return 0;
}

int pg_register(pg_client_t *c, uint32_t period_ms, uint32_t max_misses,
                uint32_t action, const pg_notify_t *notify)
{
    pg_register_msg_t   msg;
    pg_register_reply_t rep;

    memset(&msg, 0, sizeof(msg));
    memset(&rep, 0, sizeof(rep));
    fill_hdr(&msg.hdr, PG_SUBTYPE_REGISTER);
    strncpy(msg.name, c->name, PG_NAME_MAX - 1);
    msg.period_ms  = period_ms;
    msg.max_misses = max_misses;
    msg.action     = action;
    if (notify != NULL) {
        msg.notify_pid      = notify->pid;
        msg.notify_chid     = notify->chid;
        msg.notify_code     = notify->code;
        msg.notify_value    = notify->value;
        msg.notify_priority = notify->priority;
    }
    if (MsgSend(c->fd, &msg, sizeof(msg), &rep, sizeof(rep)) == -1)
        return -1;
    if (rep.status != EOK) {
        errno = rep.status;
        return -1;
    }
    c->token = rep.token;
    return 0;
}

int pg_kick(pg_client_t *c)
{
    pg_kick_msg_t   msg;
    pg_kick_reply_t rep;

    memset(&msg, 0, sizeof(msg));
    memset(&rep, 0, sizeof(rep));
    fill_hdr(&msg.hdr, PG_SUBTYPE_KICK);
    msg.token = c->token;
    if (MsgSend(c->fd, &msg, sizeof(msg), &rep, sizeof(rep)) == -1)
        return -1;
    if (rep.status != EOK) {
        errno = rep.status;
        return -1;
    }
    c->last_kicks  = rep.kicks;
    c->last_misses = rep.misses;
    c->last_state  = rep.state;
    return 0;
}

int pg_unregister(pg_client_t *c)
{
    pg_unregister_msg_t   msg;
    pg_unregister_reply_t rep;

    memset(&msg, 0, sizeof(msg));
    memset(&rep, 0, sizeof(rep));
    fill_hdr(&msg.hdr, PG_SUBTYPE_UNREGISTER);
    msg.token = c->token;
    if (MsgSend(c->fd, &msg, sizeof(msg), &rep, sizeof(rep)) == -1)
        return -1;
    if (rep.status != EOK) {
        errno = rep.status;
        return -1;
    }
    c->token = 0;
    return 0;
}

void pg_close(pg_client_t *c)
{
    if (c->fd >= 0)
        close(c->fd);
    c->fd = -1;
}

int pg_read_status(char *buf, int buf_len)
{
    int fd, total = 0;

    fd = open(PG_PATH, O_RDONLY);
    if (fd == -1)
        return -1;
    while (total < buf_len - 1) {
        int n = read(fd, buf + total, buf_len - 1 - total);
        if (n < 0) {
            close(fd);
            return -1;
        }
        if (n == 0)
            break;
        total += n;
    }
    buf[total] = '\0';
    close(fd);
    return total;
}

int pg_get_stats(pg_stats_reply_t *out)
{
    pg_stats_msg_t msg;
    int            fd;

    fd = open(PG_PATH, O_RDWR);
    if (fd == -1)
        return -1;
    memset(&msg, 0, sizeof(msg));
    memset(out, 0, sizeof(*out));
    fill_hdr(&msg.hdr, PG_SUBTYPE_GETSTATS);
    if (MsgSend(fd, &msg, sizeof(msg), out, sizeof(*out)) == -1) {
        close(fd);
        return -1;
    }
    close(fd);
    if (out->status != EOK) {
        errno = out->status;
        return -1;
    }
    return 0;
}
