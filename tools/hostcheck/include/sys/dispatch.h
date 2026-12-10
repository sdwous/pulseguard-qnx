/* HOSTCHECK STUB - see iomsg.h note. */
#ifndef _STUB_SYS_DISPATCH_H
#define _STUB_SYS_DISPATCH_H

typedef struct dispatch_s dispatch_t;
typedef struct dispatch_context_s dispatch_context_t;

dispatch_t         *dispatch_create(void);
dispatch_context_t *dispatch_context_alloc(dispatch_t *dpp);
dispatch_context_t *dispatch_block(dispatch_context_t *ctp);
int                 dispatch_handler(dispatch_context_t *ctp);

#endif
