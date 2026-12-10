/* HOSTCHECK STUB - see iomsg.h note. */
#ifndef _STUB_SYS_NEUTRINO_H
#define _STUB_SYS_NEUTRINO_H
#include <stdint.h>
#include <signal.h>
#include <time.h>
#include <sys/types.h>

struct _msg_info { pid_t pid; };

struct _pulse {
    uint16_t type;
    uint16_t subtype;
    int16_t  code;
    uint16_t _reserved;
    union sigval value;
    int32_t  scoid;
};

#define EOK 0 /* QNX success code; glibc has no EOK */
#define _NTO_SIDE_CHANNEL 0
#define _PULSE_CODE_MINAVAIL 64

/* Maps onto the host's struct sigevent; field values are irrelevant for
 * a syntax check. */
#define SIGEV_PULSE_INIT(ev, coid, prio, code, value)                  \
    do {                                                               \
        (ev)->sigev_notify = 3;                                        \
        (ev)->sigev_value.sival_int = (value);                         \
        (void)(coid); (void)(prio); (void)(code);                      \
    } while (0)

int ChannelCreate(unsigned flags);
int ConnectAttach(uint32_t nd, pid_t pid, int chid, unsigned index, int flags);
int ConnectDetach(int coid);
int MsgSend(int coid, const void *smsg, int sbytes, void *rmsg, int rbytes);
int MsgReceive(int chid, void *rmsg, int rbytes, struct _msg_info *info);
int MsgSendPulse(int coid, int priority, int code, int value);
int MsgReply(int rcvid, int status, const void *msg, int nbytes);

#endif
