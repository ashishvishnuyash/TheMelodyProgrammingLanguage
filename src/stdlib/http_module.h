#ifndef MELODY_HTTP_MODULE_H
#define MELODY_HTTP_MODULE_H

#include "value.h"

#ifdef MELODY_CURL
Value* http_async(Value** args,int argc);
Value* http_await(Value** args,int argc);
void transport_shutdown(void);
#endif

Value* create_http_module(void);

#endif
