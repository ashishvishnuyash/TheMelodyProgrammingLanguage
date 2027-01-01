/* Non-blocking single-process HTTP/1.1 + RFC 6455 WebSocket hub for Melody. */
#ifdef _WIN32
  #ifndef FD_SETSIZE
  #define FD_SETSIZE 256
  #endif
  #define WIN32_LEAN_AND_MEAN
  #include <winsock2.h>
  #include <ws2tcpip.h>
  typedef SOCKET sock_t;
  #define SOCK_BAD INVALID_SOCKET
  #define close_sock closesocket
  #define sock_err() WSAGetLastError()
#else
  #ifndef _POSIX_C_SOURCE
  #define _POSIX_C_SOURCE 200809L
  #endif
  #include <sys/types.h>
  #include <sys/socket.h>
  #include <sys/select.h>
  #include <netinet/in.h>
  #include <netinet/tcp.h>
  #include <arpa/inet.h>
  #include <netdb.h>
  #include <unistd.h>
  #include <fcntl.h>
  #include <errno.h>
  typedef int sock_t;
  #define SOCK_BAD (-1)
  #define close_sock close
  #define sock_err() errno
#endif

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "melody_plugin.h"

#define MAX_CLIENTS       200
#define MAX_HTTP_HEADERS  16384
#define MAX_BODY_BYTES    262144
#define MAX_WS_MSG_BYTES  262144
#define MAX_WRITE_BYTES   4194304
#define WS_GUID           "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"

static const MelodyAPI* api;

/* ========== SHA-1 (RFC 3174) & Base64 ========== */

static uint32_t rotl32(uint32_t x, int n) {
    return (x << n) | (x >> (32 - n));
}

static void sha1_digest(const uint8_t* data, size_t len, uint8_t out[20]) {
    uint32_t h0 = 0x67452301U;
    uint32_t h1 = 0xEFCDAB89U;
    uint32_t h2 = 0x98BADCFEU;
    uint32_t h3 = 0x10325476U;
    uint32_t h4 = 0xC3D2E1F0U;

    size_t padded = len + 1;
    while (padded % 64 != 56) padded++;
    size_t total = padded + 8;
    uint8_t* buf = (uint8_t*)calloc(total, 1);
    if (!buf) api->error(0, "ws_server: out of memory");
    memcpy(buf, data, len);
    buf[len] = 0x80;
    uint64_t bits = (uint64_t)len * 8ULL;
    for (int i = 0; i < 8; i++) {
        buf[padded + i] = (uint8_t)((bits >> (56 - i * 8)) & 0xFFU);
    }

    for (size_t off = 0; off < total; off += 64) {
        uint32_t w[80];
        for (int i = 0; i < 16; i++) {
            w[i] = ((uint32_t)buf[off + i * 4] << 24) |
                   ((uint32_t)buf[off + i * 4 + 1] << 16) |
                   ((uint32_t)buf[off + i * 4 + 2] << 8) |
                   (uint32_t)buf[off + i * 4 + 3];
        }
        for (int i = 16; i < 80; i++) {
            w[i] = rotl32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        }

        uint32_t a = h0, b = h1, c = h2, d = h3, e = h4;
        for (int i = 0; i < 80; i++) {
            uint32_t f, k;
            if (i < 20) {
                f = (b & c) | ((~b) & d);
                k = 0x5A827999U;
            } else if (i < 40) {
                f = b ^ c ^ d;
                k = 0x6ED9EBA1U;
            } else if (i < 60) {
                f = (b & c) | (b & d) | (c & d);
                k = 0x8F1BBCDCU;
            } else {
                f = b ^ c ^ d;
                k = 0xCA62C1D6U;
            }
            uint32_t temp = rotl32(a, 5) + f + e + k + w[i];
            e = d;
            d = c;
            c = rotl32(b, 30);
            b = a;
            a = temp;
        }
        h0 += a; h1 += b; h2 += c; h3 += d; h4 += e;
    }
    free(buf);

    uint32_t hh[5] = {h0, h1, h2, h3, h4};
    for (int i = 0; i < 5; i++) {
        out[i * 4]     = (uint8_t)((hh[i] >> 24) & 0xFFU);
        out[i * 4 + 1] = (uint8_t)((hh[i] >> 16) & 0xFFU);
        out[i * 4 + 2] = (uint8_t)((hh[i] >> 8) & 0xFFU);
        out[i * 4 + 3] = (uint8_t)(hh[i] & 0xFFU);
    }
}

static void base64_encode_20(const uint8_t in[20], char out[32]) {
    static const char tbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int j = 0;
    for (int i = 0; i < 20; i += 3) {
        uint32_t n = ((uint32_t)in[i]) << 16;
        if (i + 1 < 20) n |= ((uint32_t)in[i + 1]) << 8;
        if (i + 2 < 20) n |= (uint32_t)in[i + 2];
        out[j++] = tbl[(n >> 18) & 0x3F];
        out[j++] = tbl[(n >> 12) & 0x3F];
        out[j++] = (i + 1 < 20) ? tbl[(n >> 6) & 0x3F] : '=';
        out[j++] = (i + 2 < 20) ? tbl[n & 0x3F] : '=';
    }
    out[j] = '\0';
}

/* ========== Socket & Buffer Helpers ========== */

typedef enum {
    ST_HTTP = 0,
    ST_WS   = 1
} ConnState;

typedef struct {
    int id;
    sock_t fd;
    ConnState state;
    int close_after_flush;
    int close_emitted;
    int http_dispatched;

    uint8_t* rbuf;
    size_t rlen;
    size_t rcap;

    uint8_t* wbuf;
    size_t wlen;
    size_t woff;
    size_t wcap;

    uint8_t* frag_buf;
    size_t frag_len;
    size_t frag_cap;
    int frag_active;
} ClientConn;

typedef struct {
    sock_t listen_fd;
    int next_id;
    ClientConn clients[MAX_CLIENTS];
    int client_count;
} WsServer;

static int sock_would_block(int err) {
#ifdef _WIN32
    return err == WSAEWOULDBLOCK || err == WSAEINTR;
#else
    return err == EAGAIN || err == EWOULDBLOCK || err == EINTR;
#endif
}

static void set_nonblocking(sock_t fd) {
#ifdef _WIN32
    u_long mode = 1;
    ioctlsocket(fd, FIONBIO, &mode);
#else
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) fcntl(fd, F_SETFL, flags | O_NONBLOCK);
#endif
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, (const char*)&one, sizeof(one));
}

static int wsa_ready = 0;
static void ensure_sockets(void) {
#ifdef _WIN32
    if (!wsa_ready) {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
            api->error(0, "ws_server: WSAStartup failed");
        wsa_ready = 1;
    }
#else
    wsa_ready = 1;
#endif
}

static void conn_free(ClientConn* c) {
    if (c->fd != SOCK_BAD) {
        close_sock(c->fd);
        c->fd = SOCK_BAD;
    }
    free(c->rbuf); c->rbuf = NULL; c->rlen = c->rcap = 0;
    free(c->wbuf); c->wbuf = NULL; c->wlen = c->woff = c->wcap = 0;
    free(c->frag_buf); c->frag_buf = NULL; c->frag_len = c->frag_cap = 0;
}

static int queue_bytes(ClientConn* c, const void* data, size_t len) {
    if (len == 0) return 1;
    if (c->woff > 0) {
        size_t rem = c->wlen - c->woff;
        if (rem > 0) memmove(c->wbuf, c->wbuf + c->woff, rem);
        c->wlen = rem;
        c->woff = 0;
    }
    if (c->wlen + len > MAX_WRITE_BYTES) return 0;
    if (c->wlen + len > c->wcap) {
        size_t ncap = c->wcap ? c->wcap * 2 : 4096;
        while (ncap < c->wlen + len) ncap *= 2;
        uint8_t* nb = (uint8_t*)realloc(c->wbuf, ncap);
        if (!nb) return 0;
        c->wbuf = nb;
        c->wcap = ncap;
    }
    memcpy(c->wbuf + c->wlen, data, len);
    c->wlen += len;
    return 1;
}

static void flush_write(ClientConn* c) {
    while (c->fd != SOCK_BAD && c->woff < c->wlen) {
        size_t rem = c->wlen - c->woff;
        int chunk = rem > 65536 ? 65536 : (int)rem;
        int flags = 0;
#ifdef MSG_NOSIGNAL
        flags = MSG_NOSIGNAL;
#endif
        int n = send(c->fd, (const char*)(c->wbuf + c->woff), chunk, flags);
        if (n > 0) {
            c->woff += (size_t)n;
        } else {
            if (n < 0 && sock_would_block(sock_err())) break;
            c->close_after_flush = 1;
            c->woff = c->wlen;
            break;
        }
    }
    if (c->woff >= c->wlen) {
        c->wlen = 0;
        c->woff = 0;
    }
}

static int queue_ws_frame(ClientConn* c, uint8_t opcode, const void* data, size_t len) {
    uint8_t hdr[10];
    size_t hlen = 0;
    hdr[0] = (uint8_t)(0x80U | (opcode & 0x0FU));
    if (len < 126) {
        hdr[1] = (uint8_t)len;
        hlen = 2;
    } else if (len <= 65535) {
        hdr[1] = 126;
        hdr[2] = (uint8_t)((len >> 8) & 0xFFU);
        hdr[3] = (uint8_t)(len & 0xFFU);
        hlen = 4;
    } else {
        hdr[1] = 127;
        uint64_t l64 = (uint64_t)len;
        for (int i = 0; i < 8; i++) {
            hdr[2 + i] = (uint8_t)((l64 >> (56 - i * 8)) & 0xFFU);
        }
        hlen = 10;
    }
    if (!queue_bytes(c, hdr, hlen)) return 0;
    if (len > 0 && !queue_bytes(c, data, len)) return 0;
    flush_write(c);
    return 1;
}

static ClientConn* find_client(WsServer* s, int id) {
    for (int i = 0; i < s->client_count; i++) {
        if (s->clients[i].id == id) return &s->clients[i];
    }
    return NULL;
}

static void remove_client(WsServer* s, int idx) {
    conn_free(&s->clients[idx]);
    if (idx < s->client_count - 1) {
        s->clients[idx] = s->clients[s->client_count - 1];
    }
    s->client_count--;
    memset(&s->clients[s->client_count], 0, sizeof(ClientConn));
    s->clients[s->client_count].fd = SOCK_BAD;
}

static void drop_server(void* ptr) {
    WsServer* s = (WsServer*)ptr;
    if (!s) return;
    if (s->listen_fd != SOCK_BAD) {
        close_sock(s->listen_fd);
        s->listen_fd = SOCK_BAD;
    }
    for (int i = 0; i < s->client_count; i++) {
        conn_free(&s->clients[i]);
    }
    s->client_count = 0;
    free(s);
}

static WsServer* get_server(Value* v) {
    if (v->type != VAL_HANDLE || v->as.handle.drop != drop_server || !v->as.handle.ptr)
        api->error(0, "ws_server: expected an open server handle");
    return (WsServer*)v->as.handle.ptr;
}

/* ========== String & Header Parsing Helpers ========== */

static Value* string_from_slice(const char* ptr, size_t len) {
    char* copy = (char*)malloc(len + 1);
    if (!copy) api->error(0, "ws_server: out of memory");
    if (len > 0) memcpy(copy, ptr, len);
    copy[len] = '\0';
    Value* v = api->string(copy);
    free(copy);
    return v;
}

static int ci_contains_token(const char* hay, const char* needle) {
    if (!hay || !needle) return 0;
    size_t nlen = strlen(needle);
    size_t hlen = strlen(hay);
    if (nlen == 0 || hlen < nlen) return 0;
    for (size_t i = 0; i <= hlen - nlen; i++) {
        int match = 1;
        for (size_t j = 0; j < nlen; j++) {
            if (tolower((unsigned char)hay[i + j]) != tolower((unsigned char)needle[j])) {
                match = 0;
                break;
            }
        }
        if (match) return 1;
    }
    return 0;
}

static int ci_equals(const char* a, const char* b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
        a++; b++;
    }
    return *a == '\0' && *b == '\0';
}

static const char* find_header_end(const uint8_t* buf, size_t len) {
    if (len < 4) return NULL;
    for (size_t i = 0; i <= len - 4; i++) {
        if (buf[i] == '\r' && buf[i + 1] == '\n' && buf[i + 2] == '\r' && buf[i + 3] == '\n') {
            return (const char*)(buf + i);
        }
    }
    return NULL;
}

static void emit_ws_close(WsServer* s, ClientConn* c, Value* events) {
    (void)s;
    if (c->close_emitted || c->state != ST_WS) return;
    c->close_emitted = 1;
    Value* ev = api->dict();
    api->set(ev, api->string("type"), api->string("ws_close"));
    api->set(ev, api->string("client"), api->integer(c->id));
    api->append(events, ev);
}

static void consume_rbuf(ClientConn* c, size_t n) {
    if (n >= c->rlen) {
        c->rlen = 0;
        return;
    }
    memmove(c->rbuf, c->rbuf + n, c->rlen - n);
    c->rlen -= n;
}

static void send_simple_http_error(ClientConn* c, int status, const char* reason, const char* body) {
    char hdr[512];
    int blen = (int)strlen(body);
    int hlen = snprintf(hdr, sizeof(hdr),
        "HTTP/1.1 %d %s\r\nContent-Type: text/plain; charset=utf-8\r\n"
        "Content-Length: %d\r\nConnection: close\r\n\r\n",
        status, reason, blen);
    if (hlen > 0) {
        queue_bytes(c, hdr, (size_t)hlen);
        queue_bytes(c, body, (size_t)blen);
        c->close_after_flush = 1;
        flush_write(c);
    }
}

static void process_ws_frames(WsServer* s, ClientConn* c, Value* events) {
    while (c->fd != SOCK_BAD && !c->close_after_flush && c->rlen >= 2) {
        uint8_t b0 = c->rbuf[0];
        uint8_t b1 = c->rbuf[1];
        int fin = (b0 >> 7) & 1;
        int rsv = (b0 >> 4) & 7;
        uint8_t opcode = b0 & 0x0F;
        int masked = (b1 >> 7) & 1;
        uint64_t plen = b1 & 0x7FU;

        if (rsv != 0 || !masked) {
            uint8_t code_buf[2] = {0x03, 0xEA}; /* 1002 protocol error */
            queue_ws_frame(c, 0x8, code_buf, 2);
            c->close_after_flush = 1;
            emit_ws_close(s, c, events);
            break;
        }

        size_t hdr_len = 2;
        if (plen == 126) {
            if (c->rlen < 4) break;
            plen = ((uint64_t)c->rbuf[2] << 8) | (uint64_t)c->rbuf[3];
            hdr_len = 4;
        } else if (plen == 127) {
            if (c->rlen < 10) break;
            plen = 0;
            for (int i = 0; i < 8; i++) {
                plen = (plen << 8) | (uint64_t)c->rbuf[2 + i];
            }
            hdr_len = 10;
        }

        if (plen > MAX_WS_MSG_BYTES) {
            uint8_t code_buf[2] = {0x03, 0xF1}; /* 1009 message too big */
            queue_ws_frame(c, 0x8, code_buf, 2);
            c->close_after_flush = 1;
            emit_ws_close(s, c, events);
            break;
        }

        size_t frame_total = hdr_len + 4 + (size_t)plen;
        if (c->rlen < frame_total) break;

        const uint8_t* mask = c->rbuf + hdr_len;
        const uint8_t* raw_payload = mask + 4;
        size_t ulen = (size_t)plen;
        uint8_t* payload = (uint8_t*)malloc(ulen + 1);
        if (!payload) api->error(0, "ws_server: out of memory");
        for (size_t i = 0; i < ulen; i++) {
            payload[i] = raw_payload[i] ^ mask[i & 3U];
        }
        payload[ulen] = '\0';

        consume_rbuf(c, frame_total);

        if (opcode == 0x8) {
            queue_ws_frame(c, 0x8, "", 0);
            c->close_after_flush = 1;
            emit_ws_close(s, c, events);
            free(payload);
            break;
        } else if (opcode == 0x9) {
            if (ulen <= 125) queue_ws_frame(c, 0xA, payload, ulen);
            free(payload);
        } else if (opcode == 0xA) {
            free(payload);
        } else if (opcode == 0x1 || opcode == 0x0) {
            if (opcode == 0x1 && c->frag_active) {
                free(payload);
                uint8_t code_buf[2] = {0x03, 0xEA};
                queue_ws_frame(c, 0x8, code_buf, 2);
                c->close_after_flush = 1;
                emit_ws_close(s, c, events);
                break;
            }
            if (opcode == 0x0 && !c->frag_active) {
                free(payload);
                uint8_t code_buf[2] = {0x03, 0xEA};
                queue_ws_frame(c, 0x8, code_buf, 2);
                c->close_after_flush = 1;
                emit_ws_close(s, c, events);
                break;
            }
            if (memchr(payload, '\0', ulen) != NULL) {
                free(payload);
                uint8_t code_buf[2] = {0x03, 0xEF}; /* 1007 invalid text */
                queue_ws_frame(c, 0x8, code_buf, 2);
                c->close_after_flush = 1;
                emit_ws_close(s, c, events);
                break;
            }

            if (!fin || c->frag_active) {
                if (c->frag_len + ulen > MAX_WS_MSG_BYTES) {
                    free(payload);
                    uint8_t code_buf[2] = {0x03, 0xF1};
                    queue_ws_frame(c, 0x8, code_buf, 2);
                    c->close_after_flush = 1;
                    emit_ws_close(s, c, events);
                    break;
                }
                if (c->frag_len + ulen + 1 > c->frag_cap) {
                    size_t ncap = c->frag_cap ? c->frag_cap * 2 : 4096;
                    while (ncap < c->frag_len + ulen + 1) ncap *= 2;
                    uint8_t* nb = (uint8_t*)realloc(c->frag_buf, ncap);
                    if (!nb) api->error(0, "ws_server: out of memory");
                    c->frag_buf = nb;
                    c->frag_cap = ncap;
                }
                if (ulen > 0) memcpy(c->frag_buf + c->frag_len, payload, ulen);
                c->frag_len += ulen;
                c->frag_buf[c->frag_len] = '\0';
                free(payload);
                c->frag_active = !fin;
                if (fin) {
                    Value* ev = api->dict();
                    api->set(ev, api->string("type"), api->string("ws_message"));
                    api->set(ev, api->string("client"), api->integer(c->id));
                    api->set(ev, api->string("data"), api->string((const char*)c->frag_buf));
                    api->append(events, ev);
                    c->frag_len = 0;
                }
            } else {
                Value* ev = api->dict();
                api->set(ev, api->string("type"), api->string("ws_message"));
                api->set(ev, api->string("client"), api->integer(c->id));
                api->set(ev, api->string("data"), api->string((const char*)payload));
                api->append(events, ev);
                free(payload);
            }
        } else {
            free(payload);
            uint8_t code_buf[2] = {0x03, 0xEB}; /* 1003 unsupported data */
            queue_ws_frame(c, 0x8, code_buf, 2);
            c->close_after_flush = 1;
            emit_ws_close(s, c, events);
            break;
        }
    }
}

static void process_http(WsServer* s, ClientConn* c, Value* events) {
    if (c->http_dispatched || c->close_after_flush) return;

    const char* end = find_header_end(c->rbuf, c->rlen);
    if (!end) {
        if (c->rlen > MAX_HTTP_HEADERS) {
            send_simple_http_error(c, 400, "Bad Request", "Headers too large");
        }
        return;
    }

    size_t hdr_bytes = (size_t)(end - (const char*)c->rbuf);
    if (hdr_bytes > MAX_HTTP_HEADERS) {
        send_simple_http_error(c, 400, "Bad Request", "Headers too large");
        return;
    }

    char* hdr_copy = (char*)malloc(hdr_bytes + 1);
    if (!hdr_copy) api->error(0, "ws_server: out of memory");
    memcpy(hdr_copy, c->rbuf, hdr_bytes);
    hdr_copy[hdr_bytes] = '\0';

    /* Parse request line */
    char* line_end = strstr(hdr_copy, "\r\n");
    char* first_line = hdr_copy;
    if (line_end) *line_end = '\0';

    char* sp1 = strchr(first_line, ' ');
    char* sp2 = sp1 ? strchr(sp1 + 1, ' ') : NULL;
    if (!sp1 || !sp2 || sp1 == first_line || strncmp(sp2 + 1, "HTTP/1.", 7) != 0) {
        free(hdr_copy);
        send_simple_http_error(c, 400, "Bad Request", "Invalid HTTP request line");
        return;
    }
    *sp1 = '\0';
    *sp2 = '\0';
    const char* method = first_line;
    const char* target = sp1 + 1;
    if (target[0] != '/') {
        free(hdr_copy);
        send_simple_http_error(c, 400, "Bad Request", "Invalid request target");
        return;
    }

    const char* qmark = strchr(target, '?');
    Value* path_val = qmark ? string_from_slice(target, (size_t)(qmark - target)) : api->string(target);
    Value* query_val = qmark ? api->string(qmark + 1) : api->string("");
    Value* method_val = api->string(method);
    Value* headers_dict = api->dict();

    char ws_key[256] = "";
    char upgrade_hdr[128] = "";
    char conn_hdr[128] = "";
    long long content_len = 0;
    int seen_cl = 0;
    int bad_req = 0;

    char* cur = line_end ? line_end + 2 : hdr_copy + hdr_bytes;
    while (*cur) {
        char* next = strstr(cur, "\r\n");
        if (next) *next = '\0';
        char* colon = strchr(cur, ':');
        if (!colon || colon == cur) {
            bad_req = 1;
            break;
        }
        *colon = '\0';
        char* k = cur;
        char* v = colon + 1;
        while (*v == ' ' || *v == '\t') v++;
        size_t vlen = strlen(v);
        while (vlen > 0 && (v[vlen - 1] == ' ' || v[vlen - 1] == '\t')) {
            v[--vlen] = '\0';
        }
        for (char* p = k; *p; p++) *p = (char)tolower((unsigned char)*p);

        if (ci_equals(k, "transfer-encoding")) {
            bad_req = 1;
            break;
        }
        if (ci_equals(k, "content-length")) {
            if (seen_cl) { bad_req = 1; break; }
            seen_cl = 1;
            for (size_t i = 0; v[i]; i++) {
                if (!isdigit((unsigned char)v[i])) { bad_req = 1; break; }
            }
            if (bad_req) break;
            content_len = strtoll(v, NULL, 10);
            if (content_len < 0 || content_len > MAX_BODY_BYTES) { bad_req = 1; break; }
        } else if (ci_equals(k, "upgrade")) {
            snprintf(upgrade_hdr, sizeof(upgrade_hdr), "%s", v);
        } else if (ci_equals(k, "connection")) {
            snprintf(conn_hdr, sizeof(conn_hdr), "%s", v);
        } else if (ci_equals(k, "sec-websocket-key")) {
            snprintf(ws_key, sizeof(ws_key), "%s", v);
        }

        api->set(headers_dict, api->string(k), api->string(v));
        if (!next) break;
        cur = next + 2;
    }

    int is_ws = (!bad_req &&
                 strcmp(method, "GET") == 0 &&
                 ws_key[0] != '\0' &&
                 ci_contains_token(upgrade_hdr, "websocket") &&
                 ci_contains_token(conn_hdr, "upgrade"));

    free(hdr_copy);

    if (bad_req) {
        send_simple_http_error(c, 400, "Bad Request", "Malformed headers");
        return;
    }

    size_t body_off = hdr_bytes + 4;
    if (is_ws) {
        char combined[320];
        snprintf(combined, sizeof(combined), "%s%s", ws_key, WS_GUID);
        uint8_t digest[20];
        sha1_digest((const uint8_t*)combined, strlen(combined), digest);
        char accept[32];
        base64_encode_20(digest, accept);

        char hs[256];
        int hslen = snprintf(hs, sizeof(hs),
            "HTTP/1.1 101 Switching Protocols\r\n"
            "Upgrade: websocket\r\n"
            "Connection: Upgrade\r\n"
            "Sec-WebSocket-Accept: %s\r\n\r\n", accept);
        queue_bytes(c, hs, (size_t)hslen);
        flush_write(c);

        consume_rbuf(c, body_off);
        c->state = ST_WS;

        Value* ev = api->dict();
        api->set(ev, api->string("type"), api->string("ws_open"));
        api->set(ev, api->string("client"), api->integer(c->id));
        api->set(ev, api->string("path"), path_val);
        api->set(ev, api->string("query"), query_val);
        api->append(events, ev);

        process_ws_frames(s, c, events);
        return;
    }

    size_t needed = body_off + (size_t)content_len;
    if (c->rlen < needed) return;

    if (content_len > 0 && memchr(c->rbuf + body_off, '\0', (size_t)content_len) != NULL) {
        send_simple_http_error(c, 400, "Bad Request", "Unsupported binary body");
        return;
    }

    Value* body_val = string_from_slice((const char*)(c->rbuf + body_off), (size_t)content_len);
    consume_rbuf(c, needed);
    c->http_dispatched = 1;

    Value* ev = api->dict();
    api->set(ev, api->string("type"), api->string("http"));
    api->set(ev, api->string("client"), api->integer(c->id));
    api->set(ev, api->string("method"), method_val);
    api->set(ev, api->string("path"), path_val);
    api->set(ev, api->string("query"), query_val);
    api->set(ev, api->string("headers"), headers_dict);
    api->set(ev, api->string("body"), body_val);
    api->append(events, ev);
}

/* ========== Melody Plugin Functions ========== */

static Value* ws_listen(Value** args, int argc) {
    (void)argc;
    if (args[0]->type != VAL_STRING) api->error(0, "ws_server.listen(): host must be a string");
    if (args[1]->type != VAL_INT || args[1]->as.integer <= 0 || args[1]->as.integer > 65535)
        api->error(0, "ws_server.listen(): port must be 1..65535");

    ensure_sockets();

    const char* host = args[0]->as.string;
    int port = (int)args[1]->as.integer;
    char port_str[16];
    snprintf(port_str, sizeof(port_str), "%d", port);

    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = AI_PASSIVE;

    if (getaddrinfo(host, port_str, &hints, &res) != 0 || !res) {
        api->error(0, "ws_server.listen(): cannot resolve host '%s'", host);
    }

    sock_t lfd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (lfd == SOCK_BAD) {
        freeaddrinfo(res);
        api->error(0, "ws_server.listen(): socket failed");
    }

    int opt = 1;
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));
    set_nonblocking(lfd);

    if (bind(lfd, res->ai_addr, (int)res->ai_addrlen) != 0 || listen(lfd, 64) != 0) {
        int err = sock_err();
        close_sock(lfd);
        freeaddrinfo(res);
        api->error(0, "ws_server.listen(): bind/listen on '%s:%d' failed (%d)", host, port, err);
    }
    freeaddrinfo(res);

    WsServer* s = (WsServer*)calloc(1, sizeof(WsServer));
    if (!s) {
        close_sock(lfd);
        api->error(0, "ws_server.listen(): out of memory");
    }
    s->listen_fd = lfd;
    s->next_id = 1;
    for (int i = 0; i < MAX_CLIENTS; i++) s->clients[i].fd = SOCK_BAD;

    return api->handle("ws_server", s, drop_server);
}

static Value* ws_poll(Value** args, int argc) {
    (void)argc;
    WsServer* s = get_server(args[0]);
    if (args[1]->type != VAL_INT || args[1]->as.integer < 0 || args[1]->as.integer > 60000)
        api->error(0, "ws_server.poll(): timeout_ms must be 0..60000");

    Value* events = api->list();
    if (s->listen_fd == SOCK_BAD) return events;

    int timeout_ms = (int)args[1]->as.integer;
    fd_set rfds, wfds;
    FD_ZERO(&rfds);
    FD_ZERO(&wfds);
    FD_SET(s->listen_fd, &rfds);
    int max_fd = (int)s->listen_fd;
    int has_writes = 0;

    for (int i = 0; i < s->client_count; i++) {
        ClientConn* c = &s->clients[i];
        if (c->fd == SOCK_BAD) continue;
        if (!c->close_after_flush) {
            FD_SET(c->fd, &rfds);
        }
        if (c->woff < c->wlen) {
            FD_SET(c->fd, &wfds);
            has_writes = 1;
        }
        if ((int)c->fd > max_fd) max_fd = (int)c->fd;
    }

    struct timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;

    int ready = select(max_fd + 1, &rfds, has_writes ? &wfds : NULL, NULL, &tv);
    if (ready <= 0) {
        return events;
    }

    /* Accept any newly queued connections */
    if (FD_ISSET(s->listen_fd, &rfds)) {
        for (;;) {
            struct sockaddr_in addr;
            int alen = sizeof(addr);
#ifdef _WIN32
            sock_t cfd = accept(s->listen_fd, (struct sockaddr*)&addr, &alen);
#else
            sock_t cfd = accept(s->listen_fd, (struct sockaddr*)&addr, (socklen_t*)&alen);
#endif
            if (cfd == SOCK_BAD) break;
            if (s->client_count >= MAX_CLIENTS) {
                close_sock(cfd);
                continue;
            }
#ifndef _WIN32
            if (cfd >= FD_SETSIZE) {
                close_sock(cfd);
                continue;
            }
#endif
            set_nonblocking(cfd);
            ClientConn* nc = &s->clients[s->client_count++];
            memset(nc, 0, sizeof(ClientConn));
            nc->id = s->next_id++;
            nc->fd = cfd;
            nc->state = ST_HTTP;
        }
    }

    /* Read, flush, and parse existing connections */
    for (int i = s->client_count - 1; i >= 0; i--) {
        ClientConn* c = &s->clients[i];
        if (c->fd == SOCK_BAD) {
            remove_client(s, i);
            continue;
        }

        if (has_writes && FD_ISSET(c->fd, &wfds)) {
            flush_write(c);
        }

        if (!c->close_after_flush && FD_ISSET(c->fd, &rfds)) {
            uint8_t tmp[8192];
            for (;;) {
                int n = recv(c->fd, (char*)tmp, sizeof(tmp), 0);
                if (n > 0) {
                    if (c->rlen + (size_t)n > MAX_BODY_BYTES + MAX_HTTP_HEADERS) {
                        if (c->state == ST_WS) emit_ws_close(s, c, events);
                        c->close_after_flush = 1;
                        c->woff = c->wlen;
                        break;
                    }
                    if (c->rlen + (size_t)n > c->rcap) {
                        size_t ncap = c->rcap ? c->rcap * 2 : 8192;
                        while (ncap < c->rlen + (size_t)n) ncap *= 2;
                        uint8_t* nb = (uint8_t*)realloc(c->rbuf, ncap);
                        if (!nb) api->error(0, "ws_server: out of memory");
                        c->rbuf = nb;
                        c->rcap = ncap;
                    }
                    memcpy(c->rbuf + c->rlen, tmp, (size_t)n);
                    c->rlen += (size_t)n;
                } else if (n == 0) {
                    if (c->state == ST_WS) emit_ws_close(s, c, events);
                    c->close_after_flush = 1;
                    c->woff = c->wlen;
                    break;
                } else {
                    if (sock_would_block(sock_err())) break;
                    if (c->state == ST_WS) emit_ws_close(s, c, events);
                    c->close_after_flush = 1;
                    c->woff = c->wlen;
                    break;
                }
            }

            if (c->state == ST_HTTP) {
                process_http(s, c, events);
            } else {
                process_ws_frames(s, c, events);
            }
        }

        if (c->close_after_flush && c->woff >= c->wlen) {
            remove_client(s, i);
        }
    }

    return events;
}

static const char* status_reason(int status) {
    switch (status) {
        case 200: return "OK";
        case 201: return "Created";
        case 204: return "No Content";
        case 400: return "Bad Request";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 409: return "Conflict";
        case 500: return "Internal Server Error";
        default:  return status >= 400 ? "Error" : "OK";
    }
}

static Value* ws_http_reply(Value** args, int argc) {
    (void)argc;
    WsServer* s = get_server(args[0]);
    if (args[1]->type != VAL_INT || args[2]->type != VAL_INT ||
        args[3]->type != VAL_STRING || args[4]->type != VAL_STRING) {
        api->error(0, "ws_server.http_reply(srv, client_id, status, mime, body) invalid args");
    }
    int cid = (int)args[1]->as.integer;
    int status = (int)args[2]->as.integer;
    const char* mime = args[3]->as.string;
    const char* body = args[4]->as.string;
    if (status < 100 || status > 599) api->error(0, "ws_server.http_reply(): invalid status");
    if (strchr(mime, '\r') || strchr(mime, '\n')) api->error(0, "ws_server.http_reply(): invalid MIME");

    ClientConn* c = find_client(s, cid);
    if (!c || c->state != ST_HTTP) return api->boolean(0);

    size_t blen = strlen(body);
    char hdr[512];
    int hlen = snprintf(hdr, sizeof(hdr),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s; charset=utf-8\r\n"
        "Content-Length: %zu\r\n"
        "Cache-Control: no-store\r\n"
        "X-Content-Type-Options: nosniff\r\n"
        "Connection: close\r\n\r\n",
        status, status_reason(status), mime, blen);

    if (hlen <= 0 || !queue_bytes(c, hdr, (size_t)hlen) || !queue_bytes(c, body, blen)) {
        c->close_after_flush = 1;
        return api->boolean(0);
    }
    c->close_after_flush = 1;
    flush_write(c);
    if (c->close_after_flush && c->woff >= c->wlen) {
        int idx = (int)(c - s->clients);
        remove_client(s, idx);
    }
    return api->boolean(1);
}

static Value* ws_send(Value** args, int argc) {
    (void)argc;
    WsServer* s = get_server(args[0]);
    if (args[1]->type != VAL_INT || args[2]->type != VAL_STRING) {
        api->error(0, "ws_server.ws_send(srv, client_id, text) invalid args");
    }
    int cid = (int)args[1]->as.integer;
    const char* text = args[2]->as.string;
    ClientConn* c = find_client(s, cid);
    if (!c || c->state != ST_WS || c->close_after_flush) return api->boolean(0);
    int ok = queue_ws_frame(c, 0x1, text, strlen(text));
    return api->boolean(ok);
}

static Value* ws_close_client(Value** args, int argc) {
    (void)argc;
    WsServer* s = get_server(args[0]);
    if (args[1]->type != VAL_INT) api->error(0, "ws_server.ws_close_client(): expected client id");
    ClientConn* c = find_client(s, (int)args[1]->as.integer);
    if (!c) return api->boolean(0);
    if (c->state == ST_WS && !c->close_after_flush) {
        queue_ws_frame(c, 0x8, "", 0);
    }
    c->close_after_flush = 1;
    flush_write(c);
    if (c->woff >= c->wlen) {
        int idx = (int)(c - s->clients);
        remove_client(s, idx);
    }
    return api->boolean(1);
}

static Value* ws_close(Value** args, int argc) {
    (void)argc;
    WsServer* s = get_server(args[0]);
    if (s->listen_fd != SOCK_BAD) {
        close_sock(s->listen_fd);
        s->listen_fd = SOCK_BAD;
    }
    for (int i = 0; i < s->client_count; i++) {
        conn_free(&s->clients[i]);
    }
    s->client_count = 0;
    return api->null_value();
}

MDY_EXPORT Value* melody_plugin_v1(const MelodyAPI* host) {
    if (host->version != 1 || host->value_size != sizeof(Value))
        host->error(0, "ws_server: Melody plugin ABI mismatch");
    api = host;
    Value* mod = api->dict();
#define ADD(name, fn, min_a, max_a) api->set(mod, api->string(name), api->function(name, fn, min_a, max_a))
    ADD("listen",          ws_listen,       2, 2);
    ADD("poll",            ws_poll,         2, 2);
    ADD("http_reply",      ws_http_reply,   5, 5);
    ADD("ws_send",         ws_send,         3, 3);
    ADD("ws_close_client", ws_close_client, 2, 2);
    ADD("close",           ws_close,        1, 1);
#undef ADD
    return mod;
}
