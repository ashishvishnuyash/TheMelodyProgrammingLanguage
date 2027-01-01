/* Worker threads only see their own C buffers and an exclusive easy handle.
   The interpreter thread owns every Melody value and the connection pool. */
#ifdef MELODY_CURL
#include "http_module.h"
#include <curl/curl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <ctype.h>
void runtime_error(int line, const char* fmt, ...);
#define POOL_SIZE 8
#define MAX_BODY (16u*1024*1024)
typedef struct {
    char* data;
    size_t len, cap;
} Buffer;
typedef struct {
    pthread_t worker;
    pthread_mutex_t lock;
    pthread_cond_t changed;
    atomic_int cancel, done;
    int joined;
    CURL* session;
    CURLcode error;
    long status, timeout;
    char *url, *method, *type;
    Buffer body, headers, payload;
    size_t cursor;
} Job;

static CURL* idle[POOL_SIZE];
static unsigned idle_count, active;
static int initialized;

void transport_shutdown(void) {
    while (idle_count) curl_easy_cleanup(idle[--idle_count]);
    if (initialized) curl_global_cleanup();
    initialized = 0;
}

static int append(Buffer* b, const void* src, size_t n, size_t limit) {
    if (n > limit - b->len) return 0;
    size_t needed = b->len + n + 1;
    if (needed > b->cap) {
        char* p = realloc(b->data, needed * 2);
        if (!p) return 0;
        b->data = p;
        b->cap = needed * 2;
    }
    memcpy(b->data + b->len, src, n);
    b->len += n;
    b->data[b->len] = 0;
    return 1;
}

static size_t receive_body(char* buf, size_t size, size_t count, void* user) {
    Job* j = user;
    pthread_mutex_lock(&j->lock);
    int ok = !atomic_load(&j->cancel) && append(&j->body, buf, size*count, MAX_BODY);
    pthread_cond_signal(&j->changed);
    pthread_mutex_unlock(&j->lock);
    return ok ? size*count : 0;
}

static size_t receive_header(char* buf, size_t size, size_t count, void* user) {
    Job* j = user;
    return append(&j->headers, buf, size*count, 65536) ? size*count : 0;
}

static int progress(void* user, curl_off_t a, curl_off_t b, curl_off_t d, curl_off_t e) {
    return atomic_load(&((Job*)user)->cancel);
}

static void* perform(void* user) {
    Job* j = user;
    CURL* h = j->session;
    struct curl_slist* headers = NULL;
#define SET(k,v) do { j->error = curl_easy_setopt(h, CURLOPT_##k, v); if (j->error) goto finish; } while(0)
    SET(URL, j->url);
    SET(PROTOCOLS_STR, "http,https");
    SET(NOPROXY, "localhost,127.0.0.1,::1");
    SET(SSL_VERIFYPEER, 1L);
    SET(SSL_VERIFYHOST, 2L);
#ifdef _WIN32
    SET(SSL_OPTIONS, (long)CURLSSLOPT_NATIVE_CA);
#endif
    SET(NOSIGNAL, 1L);
    SET(TIMEOUT_MS, j->timeout);
    SET(CONNECTTIMEOUT_MS, j->timeout < 5000 ? j->timeout : 5000L);
    SET(WRITEFUNCTION, receive_body);
    SET(WRITEDATA, j);
    SET(HEADERFUNCTION, receive_header);
    SET(HEADERDATA, j);
    SET(XFERINFOFUNCTION, progress);
    SET(XFERINFODATA, j);
    SET(NOPROGRESS, 0L);
    if (j->payload.data) {
        headers = curl_slist_append(NULL, j->type);
        if (!headers) { j->error = CURLE_OUT_OF_MEMORY; goto finish; }
        SET(HTTPHEADER, headers);
        SET(POSTFIELDSIZE, (long)j->payload.len);
        SET(POSTFIELDS, j->payload.data);
    }
    SET(CUSTOMREQUEST, j->method);
    j->error = curl_easy_perform(h);
    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &j->status);
finish:
    curl_slist_free_all(headers);
    pthread_mutex_lock(&j->lock);
    atomic_store(&j->done, 1);
    pthread_cond_broadcast(&j->changed);
    pthread_mutex_unlock(&j->lock);
    return NULL;
#undef SET
}

static void join_job(Job* j) {
    if (j->joined) return;
    pthread_join(j->worker,NULL);
    j->joined = 1;
    active--;
    curl_easy_reset(j->session);
    idle[idle_count++] = j->session;
}

static void release(void* ptr) {
    Job* j = ptr;
    atomic_store(&j->cancel,1);
    join_job(j);
    pthread_mutex_destroy(&j->lock);
    pthread_cond_destroy(&j->changed);
    free(j->method); free(j->url); free(j->type);
    free(j->body.data); free(j->payload.data); free(j->headers.data);
    free(j);
}

static Job* job(Value* arg) {
    if (arg->type != VAL_HANDLE || arg->as.handle.drop != release || !arg->as.handle.ptr)
        runtime_error(0,"Expected an HTTP task");
    return arg->as.handle.ptr;
}

static Value* start(const char* method, Value* url, Value* payload, const char* type, long long ms) {
    if (url->type != VAL_STRING || (strncmp(url->as.string,"http://",7) && strncmp(url->as.string,"https://",8)))
        runtime_error(0,"Expected HTTP or HTTPS URL");
    if (strcmp(method,"GET") && strcmp(method,"POST") && strcmp(method,"PUT") && strcmp(method,"DELETE"))
        runtime_error(0,"Unsupported HTTP method");
    if (ms < 1 || ms > 600000 || strpbrk(type,"\r\n")) runtime_error(0,"Invalid timeout or content type");
    if (payload && payload->type != VAL_STRING && payload->type != VAL_BYTES)
        runtime_error(0,"Expected text or bytes");
    if (active == POOL_SIZE) runtime_error(0,"Await one of the eight pending HTTP tasks first");
    if (!initialized) {
        if (curl_global_init(CURL_GLOBAL_DEFAULT)) runtime_error(0,"Cannot initialize curl");
        initialized = 1;
    }
    Job* j = calloc(1, sizeof(*j));
    atomic_init(&j->done,0);
    atomic_init(&j->cancel,0);
    pthread_mutex_init(&j->lock,NULL);
    pthread_cond_init(&j->changed,NULL);
    j->joined = 1;
    j->timeout = (long)ms;
    j->method = melody_strdup(method);
    j->url = melody_strdup(url->as.string);
    j->type = malloc(strlen(type)+16);
    sprintf(j->type, "Content-Type: %s", type);
    if (payload) {
        int bytes = payload->type == VAL_BYTES;
        if (!append(&j->payload,bytes ? (void*)payload->as.bytes.data : (void*)payload->as.string,
                    bytes ? payload->as.bytes.len : strlen(payload->as.string),MAX_BODY)) {
            release(j);
            runtime_error(0,"HTTP request exceeds 16 MiB");
        }
    }
    j->session = idle_count ? idle[--idle_count] : curl_easy_init();
    if (!j->session || pthread_create(&j->worker,NULL,perform,j)) {
        if (j->session) curl_easy_cleanup(j->session);
        release(j);
        runtime_error(0,"Cannot create HTTP worker");
    }
    active++;
    j->joined = 0;
    return value_handle("http_task",j,release);
}

Value* http_async(Value** args,int argc) {
    if (args[0]->type != VAL_STRING || (argc >= 4 && args[3]->type != VAL_INT) ||
        (argc >= 5 && args[4]->type != VAL_STRING)) runtime_error(0,"Expected method, URL, optional body, timeout and MIME type");
    return start(args[0]->as.string,args[1],argc>=3 && args[2]->type!=VAL_NULL ? args[2] : NULL,
                 argc>=5 ? args[4]->as.string : "application/json",argc>=4 ? args[3]->as.integer : 30000);
}
static Value* ready(Value** args,int argc) {
    return value_new_bool(atomic_load(&job(args[0])->done));
}
static Value* cancel(Value** args,int argc) {
    Job* j = job(args[0]);
    if (!atomic_load(&j->done)) atomic_store(&j->cancel,1);
    return value_new_null();
}
static void check_job(Job* j) {
    join_job(j);
    if (atomic_load(&j->cancel)) runtime_error(0,"HTTP task cancelled");
    if (j->error) runtime_error(0,"HTTP: %s",curl_easy_strerror(j->error));
}

static Value* next_line(Value** args,int argc) {
    Job* j = job(args[0]);
    pthread_mutex_lock(&j->lock);
    while (1) {
        size_t len = j->body.len - j->cursor;
        char* first = len ? j->body.data+j->cursor : NULL;
        char* end = len ? memchr(first,'\n',len) : NULL;
        if (end || atomic_load(&j->done)) {
            if (!len) {
                pthread_mutex_unlock(&j->lock);
                check_job(j);
                return value_new_null();
            }
            if (end) len = (size_t)(end-first);
            j->cursor += len + (end != NULL);
            if (len && first[len-1]=='\r') len--;
            char* line = melody_strndup(first,len);
            pthread_mutex_unlock(&j->lock);
            return value_new_string_take(line);
        }
        pthread_cond_wait(&j->changed,&j->lock);
    }
}

Value* http_await(Value** args,int argc) {
    Job* j = job(args[0]);
    check_job(j);
    Value* result = value_new_dict();
    Value* headers = value_new_dict();
    const char* p = j->headers.data;
    while (p && *p) {
        const char* end = strchr(p,'\n');
        if (!end) break;
        const char* sep = memchr(p,':',end-p);
        if (sep) {
            const char* value = sep+1;
            while (value<end && isspace((unsigned char)*value)) value++;
            size_t n = end-value;
            if (n && value[n-1]=='\r') n--;
            dict_set(headers,value_new_string_take(melody_strndup(p,sep-p)),value_new_string_take(melody_strndup(value,n)));
        }
        p = end+1;
    }
    const char* body = j->body.data ? j->body.data : "";
    dict_set(result,value_new_string("headers"),headers);
    dict_set(result,value_new_string("status"),value_new_int(j->status));
    dict_set(result,value_new_string("body"),value_new_string(body));
    dict_set(result,value_new_string("bytes"),value_bytes(body,j->body.len));
    return result;
}
static Value* sync_request(const char* method,Value** args,int argc) {
    if (argc>2 && args[2]->type!=VAL_STRING) runtime_error(0,"Expected MIME type");
    const char* type = argc>2 ? args[2]->as.string : !strcmp(method,"POST") ?
        "application/x-www-form-urlencoded" : "application/json";
    Value* task = start(method,args[0],argc>1 ? args[1] : NULL,type,30000);
    return http_await(&task,1);
}
#define METHOD(name,verb) static Value* name(Value** a,int n){return sync_request(verb,a,n);}
METHOD(http_get,"GET")
METHOD(http_post,"POST")
METHOD(http_put,"PUT")
METHOD(http_delete,"DELETE")

#include "websocket.inc"

Value* create_http_module(void) {
    static _Thread_local Value* cached;
    if (cached) return cached;
    Value* mod = value_new_dict();
#define FN(name,fn,min,max) dict_set(mod,value_new_string(name),value_new_builtin(name,fn,min,max))
#if LIBCURL_VERSION_NUM >= 0x075600
    FN("ws_open",ws_open,1,1); FN("ws_send",ws_send_text,2,2);
    FN("ws_read",ws_read_text,1,1); FN("ws_close",ws_close,1,1);
#endif
    FN("get",http_get,1,1); FN("post",http_post,2,3); FN("put",http_put,2,3);
    FN("delete",http_delete,1,1); FN("start",http_async,2,5); FN("await",http_await,1,1);
    FN("ready",ready,1,1); FN("cancel",cancel,1,1); FN("next_line",next_line,1,1);
    heap_cache(&cached,mod);
    return mod;
}
#endif
