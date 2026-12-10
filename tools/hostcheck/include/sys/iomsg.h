/* HOSTCHECK STUB - approximates the QNX 8.0 header for syntax checking
 * only. Never used in the real build (the SDP provides the real one). */
#ifndef _STUB_SYS_IOMSG_H
#define _STUB_SYS_IOMSG_H
#include <stdint.h>

struct _io_msg {
    uint16_t type;
    uint16_t combine_len;
    uint16_t mgrid;
    uint16_t subtype;
};

#define _IO_MSG 14

typedef struct { struct { uint32_t nbytes; uint32_t xtype; } i; } io_read_t;
typedef struct { struct { uint32_t nbytes; uint32_t xtype; } i; } io_write_t;
typedef struct { struct _io_msg i; } io_msg_t;

#define _IO_XTYPE_NONE   0
#define _IO_XTYPE_OFFSET 1
#define _IO_XTYPE_MASK   0xff

struct _xtype_offset { int64_t offset; };
#define _IO_INPUT_PAYLOAD(msg) ((void *)((char *)(msg) + sizeof((msg)->i)))
#define _IO_SET_WRITE_NBYTES(ctp, n) ((void)(ctp), (void)(n))

#endif
