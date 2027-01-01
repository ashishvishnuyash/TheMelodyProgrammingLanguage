#ifndef MELODY_NATIVE_H
#define MELODY_NATIVE_H

#include "env.h"

int native_check(const char* source,const char* path);
int native_export(const char* source, Env* builtins);
int app_emit(FILE* out, const char* path, struct ASTNode* program);
int native_build(const char* source, const char* path, const char* output, Env* builtins, int app, int llvm);

#endif
