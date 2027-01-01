/* Small-message WebSocket client over libcurl, including verified wss.
   Each call waits for at most five seconds of socket inactivity. */
#if LIBCURL_VERSION_NUM >= 0x075600
#ifndef _WIN32
#include <sys/select.h>
#endif
static void drop_ws(void* p) { curl_easy_cleanup(p); }
static CURL* socket_handle(Value* v) {
    if (v->type!=VAL_HANDLE || v->as.handle.drop!=drop_ws || !v->as.handle.ptr)
        runtime_error(0,"Expected open WebSocket");
    return v->as.handle.ptr;
}
static int ws_wait(CURL* h,int reading) {
    curl_socket_t fd=CURL_SOCKET_BAD;
    if (curl_easy_getinfo(h,CURLINFO_ACTIVESOCKET,&fd) || fd==CURL_SOCKET_BAD) return 0;
#ifndef _WIN32
    if (fd>=FD_SETSIZE) return 0;
#endif
    fd_set fds;
    FD_ZERO(&fds); FD_SET(fd,&fds);
    struct timeval tv={5,0};
    return select((int)fd+1,reading?&fds:NULL,reading?NULL:&fds,NULL,&tv)>0;
}
static Value* ws_open(Value** args,int argc) {
    if (args[0]->type!=VAL_STRING ||
        (strncmp(args[0]->as.string,"ws://",5) && strncmp(args[0]->as.string,"wss://",6)))
        runtime_error(0,"Expected ws:// or wss:// URL");
    if (!initialized) {
        if (curl_global_init(CURL_GLOBAL_DEFAULT)) runtime_error(0,"Cannot initialize curl");
        initialized=1;
    }
    CURL* h=curl_easy_init();
    if (!h) runtime_error(0,"Cannot open WebSocket");
    CURLcode e;
#define OPT(key,value) if ((e=curl_easy_setopt(h,CURLOPT_##key,value))) goto fail
    OPT(URL,args[0]->as.string);
    OPT(PROTOCOLS_STR,"ws,wss");
    OPT(CONNECT_ONLY,2L);
    OPT(TIMEOUT_MS,5000L);
    OPT(NOPROXY,"localhost,127.0.0.1,::1");
    OPT(SSL_VERIFYPEER,1L);
    OPT(SSL_VERIFYHOST,2L);
#ifdef _WIN32
    OPT(SSL_OPTIONS,(long)CURLSSLOPT_NATIVE_CA);
#endif
#undef OPT
    e=curl_easy_perform(h);
    if (!e) return value_handle("websocket",h,drop_ws);
fail:
    curl_easy_cleanup(h);
    runtime_error(0,"WebSocket connection: %s",curl_easy_strerror(e));
    return NULL;
}
static Value* ws_send_text(Value** args,int n) {
    CURL* h=socket_handle(args[0]);
    if (args[1]->type!=VAL_STRING || strlen(args[1]->as.string)>65535)
        runtime_error(0,"Expected text up to 65535 bytes");
    const char* p=args[1]->as.string;
    size_t left=strlen(p);
    do {
        size_t sent=0;
        CURLcode code=curl_ws_send(h,p,left,&sent,0,CURLWS_TEXT);
        if (code && code!=CURLE_AGAIN) runtime_error(0,"WebSocket write failed");
        p+=sent; left-=sent;
        if (code==CURLE_AGAIN && !ws_wait(h,0)) runtime_error(0,"WebSocket write timeout");
        if (!code && !sent && left) runtime_error(0,"WebSocket write stalled");
    } while (left);
    return value_new_null();
}
static Value* ws_read_text(Value** args,int n) {
    CURL* h=socket_handle(args[0]);
    char buf[65536];
    size_t total=0;
    for (;;) {
        const struct curl_ws_frame* meta=NULL;
        size_t size=0;
        CURLcode code=curl_ws_recv(h,buf+total,sizeof(buf)-1-total,&size,&meta);
        if (code==CURLE_AGAIN) {
            if (!ws_wait(h,1)) runtime_error(0,"WebSocket read timeout");
            continue;
        }
        if (code==CURLE_GOT_NOTHING) return value_new_null();
        if (code || !meta) runtime_error(0,"WebSocket read failed");
        if (meta->flags & CURLWS_CLOSE) return value_new_null();
        if (meta->flags & (CURLWS_PONG|CURLWS_PING)) continue;
        if (meta->flags & CURLWS_BINARY || memchr(buf+total,0,size)) runtime_error(0,"Expected text WebSocket message");
        total+=size;
        if (!meta->bytesleft && !(meta->flags&CURLWS_CONT)) {
            buf[total]=0;
            return value_new_string(buf);
        }
        if (total>=sizeof(buf)-1) runtime_error(0,"WebSocket text exceeds 65535 bytes");
    }
}
static Value* ws_close(Value** args,int argc) {
    CURL* h=socket_handle(args[0]);
    size_t sent;
    curl_ws_send(h,"",0,&sent,0,CURLWS_CLOSE);
    curl_easy_cleanup(h);
    args[0]->as.handle.ptr=NULL;
    return value_new_null();
}
#endif
