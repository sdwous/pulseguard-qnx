/* HOSTCHECK STUB - see iomsg.h note. */
#ifndef _STUB_SYS_IOFUNC_H
#define _STUB_SYS_IOFUNC_H
#include <sys/types.h>

typedef struct { int _dummy; } iofunc_attr_t;
typedef struct { off_t offset; } iofunc_ocb_t;

typedef struct { int (*open)(); } resmgr_connect_funcs_t;
typedef struct {
    int (*read)();
    int (*write)();
    int (*msg)();
} resmgr_io_funcs_t;

#define _RESMGR_CONNECT_NFUNCS 1
#define _RESMGR_IO_NFUNCS      1

void iofunc_func_init(int nconnect, resmgr_connect_funcs_t *connect,
                      int nio, resmgr_io_funcs_t *io);
void iofunc_attr_init(iofunc_attr_t *attr, mode_t mode,
                      iofunc_attr_t *pud, void *info);
int iofunc_read_verify(void *ctp, void *msg, void *ocb, void *attr);
int iofunc_write_verify(void *ctp, void *msg, void *ocb, void *attr);

#endif
