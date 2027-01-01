#include "sqlite_module.h"
#include "sqlite3.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

/* Forward-declare from interpreter.c */
void runtime_error(int line, const char* fmt, ...);

/* ========== Helpers ========== */

static void module_add_fn(Value* mod, const char* name, BuiltinFn fn, int min, int max) {
    Value* key = value_new_string(name);
    Value* fn_val = value_new_builtin(name, fn, min, max);
    dict_set(mod, key, fn_val);
}

/* ========== Functions ========== */

static void drop_database(void* db) { sqlite3_close_v2(db); }
static sqlite3* database(Value* v) {
    if (v->type!=VAL_HANDLE || v->as.handle.drop!=drop_database || !v->as.handle.ptr)
        runtime_error(0,"Expected an open SQLite database");
    return v->as.handle.ptr;
}

static Value* builtin_sqlite_open(Value** args, int argc) {
    if (args[0]->type != VAL_STRING) runtime_error(0,"Expected a database path");
    sqlite3* db = NULL;
    if (sqlite3_open(args[0]->as.string,&db)!=SQLITE_OK) {
        char msg[256];
        snprintf(msg,sizeof msg,"%s",sqlite3_errmsg(db));
        sqlite3_close(db);
        runtime_error(0,"sqlite.open: %s",msg);
    }
    return value_handle("database",db,drop_database);
}

static sqlite3_stmt* prepare(Value** args,int argc) {
    sqlite3* db = database(args[0]);
    if (args[1]->type != VAL_STRING || (argc==3 && args[2]->type!=VAL_LIST))
        runtime_error(0,"Expected SQL text and optional parameter list");
    sqlite3_stmt* st = NULL;
    if (sqlite3_prepare_v2(db,args[1]->as.string,-1,&st,NULL)!=SQLITE_OK || !st)
        runtime_error(0,"sqlite: %s",sqlite3_errmsg(db));
    int count = argc==3 ? args[2]->as.list.count : 0;
    if (count != sqlite3_bind_parameter_count(st)) {
        sqlite3_finalize(st);
        runtime_error(0,"Wrong number of SQL parameters");
    }
    for (int i=0;i<count;i++) {
        Value* v = args[2]->as.list.items[i];
        int rc = SQLITE_MISMATCH;
        switch(v->type) {
            case VAL_NULL: rc=sqlite3_bind_null(st,i+1); break;
            case VAL_BOOL: rc=sqlite3_bind_int(st,i+1,v->as.boolean); break;
            case VAL_INT: rc=sqlite3_bind_int64(st,i+1,v->as.integer); break;
            case VAL_FLOAT: rc=sqlite3_bind_double(st,i+1,v->as.floating); break;
            case VAL_STRING: rc=sqlite3_bind_text(st,i+1,v->as.string,-1,SQLITE_TRANSIENT); break;
            case VAL_BYTES: rc=sqlite3_bind_blob64(st,i+1,v->as.bytes.data,v->as.bytes.len,SQLITE_TRANSIENT); break;
            default: break;
        }
        if (rc!=SQLITE_OK) {
            sqlite3_finalize(st);
            runtime_error(0,"Invalid SQL parameter at index %d",i);
        }
    }
    return st;
}

static Value* builtin_sqlite_exec(Value** args,int argc) {
    sqlite3* db = database(args[0]);
    if (argc==2 && args[1]->type==VAL_STRING) {
        if (sqlite3_exec(db,args[1]->as.string,NULL,NULL,NULL)!=SQLITE_OK)
            runtime_error(0,"sqlite.exec: %s",sqlite3_errmsg(db));
    } else {
        sqlite3_stmt* st=prepare(args,argc);
        int rc=sqlite3_step(st);
        sqlite3_finalize(st);
        if (rc!=SQLITE_DONE) runtime_error(0,"sqlite.exec: %s",sqlite3_errmsg(db));
    }
    return value_new_null();
}

/* sqlite.query(db, sql) -> list of dicts */
static Value* builtin_sqlite_query(Value** args, int argc) {
    sqlite3* db = database(args[0]);
    sqlite3_stmt* stmt = prepare(args,argc);
    int rc;
    Value* result = value_new_list();
    int col_count = sqlite3_column_count(stmt);

    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        Value* row = value_new_dict();
        for (int i = 0; i < col_count; i++) {
            Value* key = value_new_string(sqlite3_column_name(stmt, i));
            Value* val;
            switch (sqlite3_column_type(stmt, i)) {
                case SQLITE_INTEGER:
                    val = value_new_int(sqlite3_column_int64(stmt, i));
                    break;
                case SQLITE_FLOAT:
                    val = value_new_float(sqlite3_column_double(stmt, i));
                    break;
                case SQLITE_TEXT:
                    val = value_new_string((const char*)sqlite3_column_text(stmt, i));
                    break;
                case SQLITE_BLOB:
                    val = value_bytes(sqlite3_column_blob(stmt,i),sqlite3_column_bytes(stmt,i));
                    break;
                case SQLITE_NULL:
                default:
                    val = value_new_null();
                    break;
            }
            dict_set(row, key, val);
        }
        list_append(result, row);
    }

    sqlite3_finalize(stmt);
    if (rc!=SQLITE_DONE) runtime_error(0,"sqlite.query: %s",sqlite3_errmsg(db));
    return result;
}

/* sqlite.close(db) -> null */
static Value* builtin_sqlite_close(Value** args, int argc) {
    drop_database(database(args[0]));
    args[0]->as.handle.ptr = NULL;
    return value_new_null();
}

/* ========== Module Creation ========== */

Value* create_sqlite_module(void) {
    static _Thread_local Value* cached;
    if (cached) return cached;

    Value* mod = value_new_dict();
    module_add_fn(mod, "open",  builtin_sqlite_open,  1, 1);
    module_add_fn(mod, "exec",  builtin_sqlite_exec,  2, 3);
    module_add_fn(mod, "query", builtin_sqlite_query,  2, 3);
    module_add_fn(mod, "close", builtin_sqlite_close,  1, 1);

    heap_cache(&cached, mod);
    return mod;
}
