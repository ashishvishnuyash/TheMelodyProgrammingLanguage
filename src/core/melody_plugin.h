#ifndef MELODY_PLUGIN_H
#define MELODY_PLUGIN_H
#include "value.h"
#ifdef _WIN32
#define MDY_EXPORT __declspec(dllexport)
#else
#define MDY_EXPORT __attribute__((visibility("default")))
#endif

/* Callbacks run on the interpreter thread. Arguments are borrowed until
   return. Store native state in a handle and release it through drop. */
typedef struct {
    unsigned version;
    size_t value_size;
    Value* (*null_value)(void);
    Value* (*boolean)(int);
    Value* (*integer)(long long);
    Value* (*floating)(double);
    Value* (*string)(const char*);
    Value* (*bytes)(const void*,size_t);
    Value* (*list)(void);
    Value* (*dict)(void);
    Value* (*function)(const char*,BuiltinFn,int,int);
    Value* (*handle)(const char*,void*,void (*)(void*));
    void (*append)(Value*,Value*);
    void (*set)(Value*,Value*,Value*);
    void (*error)(int,const char*,...);
} MelodyAPI;
typedef Value* (*MelodyInit)(const MelodyAPI*);
Value* melody_load(const char* path);
#endif
