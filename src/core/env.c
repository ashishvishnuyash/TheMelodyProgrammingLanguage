#include "env.h"
#include <stdio.h>
#include <string.h>

/* FNV-1a hash */
static unsigned int hash_string(const char* key) {
    unsigned int hash = 2166136261u;
    while (*key) {
        hash ^= (unsigned char)*key++;
        hash *= 16777619u;
    }
    return hash;
}

Env* env_new(Env* parent) {
    Env* env = heap_new(sizeof(Env), HEAP_ENV);
    env->capacity = ENV_INIT_CAP;
    env->count = 0;
    env->parent = parent;
    env->entries = (EnvEntry*)calloc(env->capacity, sizeof(EnvEntry));
    return env;
}

void env_destroy(Env* env) {
    if (!env) return;
    for (int i = 0; i < env->capacity; i++) {
        if (env->entries[i].occupied) {
            free(env->entries[i].key);
        }
    }
    free(env->entries);
    free(env);
}

/* Find entry in a single scope (not parent). Returns slot index or -1. */
static int env_find_local(Env* env, const char* name) {
    unsigned int idx = hash_string(name) % env->capacity;
    for (int i = 0; i < env->capacity; i++) {
        int slot = (idx + i) % env->capacity;
        if (!env->entries[slot].occupied) return -1;
        if (strcmp(env->entries[slot].key, name) == 0) return slot;
    }
    return -1;
}

/* Resize when load factor > 0.7 */
static void env_resize(Env* env) {
    int old_cap = env->capacity;
    EnvEntry* old = env->entries;

    env->capacity *= 2;
    env->entries = (EnvEntry*)calloc(env->capacity, sizeof(EnvEntry));
    env->count = 0;

    for (int i = 0; i < old_cap; i++) {
        if (old[i].occupied) {
            env_set_local(env,old[i].key,old[i].value);
            env->entries[env_find_local(env,old[i].key)].annotation=old[i].annotation;
            free(old[i].key); /* env_set_local makes its own copy */
        }
    }
    free(old);
}

void runtime_error(int line, const char* fmt, ...);
void env_check(Env* env,const char* name,const char* annotation,Value* val) {
    if (!annotation || !strcmp(annotation,value_type_name(val))) return;
    if (!strcmp(annotation,"@type")) {
        int slot=env_find_local(env,annotation);
        if (slot<0) {
            env_set_local(env,annotation,value_new_string(value_type_name(val)));
            return;
        }
        annotation=env->entries[slot].value->as.string;
        if (!strcmp(annotation,value_type_name(val))) return;
    }
    Value* schema=env_get(env,annotation);
    if (schema && schema->type==VAL_DICT) {
        Value* kind=dict_get(schema,value_new_string("@schema"));
        if (kind && kind->type==VAL_STRING && !strcmp(kind->as.string,"enum")) {
            for (int i=1;i<schema->as.dict.count;i++)
                if (value_equals(val,schema->as.dict.values[i])) return;
        } else if (kind && kind->type==VAL_STRING && !strcmp(kind->as.string,"interface") &&
                   (val->type==VAL_DICT || val->type==VAL_OBJECT)) {
            for (int i=1;i<schema->as.dict.count;i++) {
                Value* key=schema->as.dict.keys[i];
                Value* type=schema->as.dict.values[i];
                if (key->type!=VAL_STRING || type->type!=VAL_STRING) runtime_error(0,"Invalid interface");
                Value* field=dict_get(val->type==VAL_DICT ? val : val->as.object.fields,key);
                if (!field && val->type==VAL_OBJECT)
                    for (Value* c=val->as.object.klass;c && !field;c=c->as.klass.superclass)
                        field=dict_get(c->as.klass.methods,key);
                if (!field || strcmp(value_type_name(field),type->as.string))
                    runtime_error(0,"%s requires %s.%s of type %s",name,annotation,key->as.string,type->as.string);
            }
            return;
        }
    }
    runtime_error(0,"%s expects %s, got %s",name,annotation,value_type_name(val));
}

void env_bind(Env* env, const char* name, Value* val, const char* annotation) {
    env_check(env,name,annotation,val);
    env_set_local(env, name, val);
    env->entries[env_find_local(env, name)].annotation = annotation;
}

/* Insert or update in current scope only. */
void env_set_local(Env* env, const char* name, Value* val) {
    if ((double)env->count / env->capacity > 0.7) env_resize(env);

    unsigned int idx = hash_string(name) % env->capacity;
    for (int i = 0; i < env->capacity; i++) {
        int slot = (idx + i) % env->capacity;
        if (!env->entries[slot].occupied) {
            env->entries[slot].key = melody_strdup(name);
            env->entries[slot].value = val;
            env->entries[slot].occupied = 1;
            env->count++;
            return;
        }
        if (strcmp(env->entries[slot].key, name) == 0) {
            env->entries[slot].value = val;
            return;
        }
    }
}

/* Set variable: update existing in any scope, or create in current. */
void env_set(Env* env, const char* name, Value* val) {
    /* Walk up the scope chain looking for an existing binding */
    Env* e = env;
    while (e) {
        int slot = env_find_local(e, name);
        if (slot >= 0) {
            env_check(e,name, e->entries[slot].annotation, val);
            e->entries[slot].value = val;
            return;
        }
        e = e->parent;
    }
    /* Not found anywhere -- create in current scope */
    env_set_local(env, name, val);
}

/* Get variable, searching up the scope chain. */
Value* env_get(Env* env, const char* name) {
    Env* e = env;
    while (e) {
        int slot = env_find_local(e, name);
        if (slot >= 0) return e->entries[slot].value;
        e = e->parent;
    }
    return NULL;
}

int env_has(Env* env, const char* name) {
    return env_get(env, name) != NULL;
}
