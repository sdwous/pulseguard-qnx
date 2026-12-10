/* HOSTCHECK STUB - see iomsg.h note. */
#ifndef _STUB_SYS_RESMGR_H
#define _STUB_SYS_RESMGR_H
#include <sys/iofunc.h>
#include <sys/neutrino.h>

typedef struct {
    int              rcvid;
    struct _msg_info info;
} resmgr_context_t;

typedef struct {
    unsigned nparts_max;
    unsigned msg_max_size;
} resmgr_attr_t;

#define _FTYPE_ANY      0
#define _RESMGR_NOREPLY (-1)

int resmgr_attach(void *dpp, resmgr_attr_t *attr, const char *path,
                  int file_type, unsigned flags,
                  resmgr_connect_funcs_t *connect,
                  resmgr_io_funcs_t *io, iofunc_attr_t *handle);
int resmgr_msgget(resmgr_context_t *ctp, void *buf, int size, int offset);
int resmgr_msgread(resmgr_context_t *ctp, void *buf, int nbytes, int offset);

#endif
