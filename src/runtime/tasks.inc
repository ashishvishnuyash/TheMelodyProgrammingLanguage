/* CPU workers share immutable function syntax only. The worker owns its
   environment and heap. JSON is copied at both ends of the boundary. */
#include <pthread.h>
#include <stdatomic.h>
typedef struct {
    pthread_t thread;
    atomic_int cancelled, done;
    int joined;
    char *input, *output, *error, *name;
    char** params;
    ASTNode* body;
    jmp_buf abort;
} CpuJob;
static _Thread_local CpuJob* worker;
static _Thread_local int outstanding;

static void portable(Value* v,int depth) {
    if (depth>128) runtime_error(0,"Worker data is cyclic or too deep");
    if (v->type==VAL_LIST) {
        for (int i=0;i<v->as.list.count;i++) portable(v->as.list.items[i],depth+1);
    } else if (v->type==VAL_DICT) {
        for (int i=0;i<v->as.dict.count;i++) {
            if (v->as.dict.keys[i]->type!=VAL_STRING) runtime_error(0,"Expected string keys");
            portable(v->as.dict.values[i],depth+1);
        }
    } else if (v->type > VAL_STRING) runtime_error(0,"Expected JSON data");
}
static char* copy_data(Value* v) {
    portable(v,0);
    return melody_strdup(builtin_json_stringify(&v,1)->as.string);
}
static Value* parse_data(const char* text) {
    Value* arg=value_new_string(text);
    return builtin_json_parse(&arg,1);
}

static void* execute_job(void* opaque) {
    CpuJob* job=opaque;
    worker=job;
    Interpreter* vm=interp_new();
    TryFrame trap={0};
    vm->try_stack=&trap;
    if (setjmp(job->abort)) job->error=melody_strdup("Task cancelled");
    else if (setjmp(trap.buf)) job->error=value_to_string(vm->thrown_value);
    else {
        Value* fn=value_new_function(job->name,job->params,1,job->body,vm->global_env);
        env_set_local(vm->global_env,job->name,fn);
        Value* input=parse_data(job->input);
        job->output=copy_data(interp_eval_fn_call(fn,&input,1));
    }
    interp_free(vm);
    worker=NULL;
    atomic_store(&job->done,1);
    return NULL;
}
static void finish_job(CpuJob* j) {
    if (!j->joined) { pthread_join(j->thread,NULL); j->joined=1; outstanding--; }
}
static void drop_job(void* ptr) {
    CpuJob* j=ptr;
    atomic_store(&j->cancelled,1);
    finish_job(j);
    free(j->name); free(j->input); free(j->output); free(j->error); free(j);
}
static CpuJob* cpu_job(Value* v) {
    if (v->type!=VAL_HANDLE || v->as.handle.drop!=drop_job) runtime_error(0,"Expected CPU task");
    return v->as.handle.ptr;
}
static Value* start_cpu(Value** args,int count) {
    if (worker) runtime_error(0,"Cannot start workers from a worker");
    if (outstanding>=16) runtime_error(0,"Await one of the 16 outstanding CPU tasks");
    Value* fn=args[0];
    if (fn->type!=VAL_FUNCTION || fn->as.func.param_count!=1)
        runtime_error(0,"async expects a one-parameter function and data");
    char* input=copy_data(args[1]);
    CpuJob* j=calloc(1,sizeof(*j));
    if (!j) { free(input); runtime_error(0,"Out of memory"); }
    j->input=input;
    j->name=melody_strdup(fn->as.func.name);
    j->body=fn->as.func.body;
    j->params=fn->as.func.params;
    atomic_init(&j->cancelled,0);
    atomic_init(&j->done,0);
    if (pthread_create(&j->thread,NULL,execute_job,j)) {
        j->joined=1; drop_job(j); runtime_error(0,"Unable to start worker");
    }
    outstanding++;
    return value_handle("task",j,drop_job);
}
static Value* start_async(Value** args,int argc) {
#ifdef MELODY_CURL
    if (args[0]->type==VAL_STRING && !worker) return http_async(args,argc);
#endif
    if (argc!=2) runtime_error(0,"Expected function and input");
    return start_cpu(args,argc);
}
static Value* wait_async(Value** args,int argc) {
#ifdef MELODY_CURL
    if (args[0]->type==VAL_HANDLE && args[0]->as.handle.drop!=drop_job) return http_await(args,argc);
#endif
    CpuJob* j=cpu_job(args[0]);
    finish_job(j);
    if (j->error) runtime_error(0,"%s",j->error);
    return parse_data(j->output);
}
static Value* cancel_cpu(Value** args,int argc) {
    atomic_store(&cpu_job(args[0])->cancelled,1);
    return value_new_null();
}
static Value* ready_cpu(Value** args,int argc) {
    return value_new_bool(atomic_load(&cpu_job(args[0])->done));
}
static Value* create_task_module(void) {
    Value* m=value_new_dict();
    module_add_fn(m,"spawn",start_cpu,2,2);
    module_add_fn(m,"join",wait_async,1,1);
    module_add_fn(m,"ready",ready_cpu,1,1);
    module_add_fn(m,"cancel",cancel_cpu,1,1);
    return m;
}
