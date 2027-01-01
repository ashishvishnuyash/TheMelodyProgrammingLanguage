/* Application backend. Emit C control flow for statement blocks and direct
   operations for expressions. Retain metadata for closures and diagnostics. */
#include "interpreter.h"
#include "native.h"
#ifndef _WIN32
#include <strings.h>
#endif
typedef struct {
    FILE* out;
    ASTNode** nodes;
    int used, capacity, modules;
    struct { char path[4096]; ASTNode* root; int id; } unit[256];
    int failed;
} Image;

static int enqueue(Image* im, ASTNode* node) {
    if (im->used == im->capacity) {
        im->capacity = im->capacity ? im->capacity * 2 : 512;
        im->nodes = realloc(im->nodes, im->capacity * sizeof(*im->nodes));
        if (!im->nodes) abort();
    }
    im->nodes[im->used] = node;
    return im->used++;
}

static void string(FILE* out, const char* s) {
    if (!s) { fputs("NULL",out); return; }
    fputc('"',out);
    for (const unsigned char* p=(const unsigned char*)s; *p; p++)
        if (*p >= 32 && *p < 127 && *p!='"' && *p!='\\' && *p!='?') fputc(*p,out);
        else fprintf(out,"\\%03o",*p);
    fputc('"',out);
}
static void names(FILE* out, char** list, int count) {
    if (!count) { fputs("NULL",out); return; }
    fputs("(char*[]){",out);
    for (int i=0; i<count; i++) { string(out,list[i]); fputc(',',out); }
    fputc('}',out);
}
static void child(Image* im, ASTNode* node) {
    if (node) fprintf(im->out,"&nodes[%d]",enqueue(im,node));
    else fputs("NULL",im->out);
}
static void children(Image* im, ASTNode** list, int count) {
    if (!count) { fputs("NULL",im->out); return; }
    fputs("(ASTNode*[]){",im->out);
    for (int i=0;i<count;i++) { child(im,list[i]); fputc(',',im->out); }
    fputc('}',im->out);
}

/* Resolve literal imports once. Computed names keep runtime resolution. */
static int dependency(Image* im, ASTNode* n) {
    ASTNode* path = n->data.import_path;
    if (path->type != NODE_STRING_LIT) return -1;
    const char* name = path->data.string_val;
    const char* builtin[] = {"math","random","json","file","net","os","time","path","http",
        "sqlite","cli","regex","crypto","uuid","url","log","env","ui","task",NULL};
    for (int i=0;builtin[i];i++) if (!strcmp(name,builtin[i])) return -1;
    char full[4096];
    FILE* f = resolve_module(n->file,name,full);
    if (!f) return -1; /* a missing optional dependency may be caught at runtime */
    for (int i=0;i<im->modules;i++) {
#ifdef _WIN32
        int match = !_stricmp(full,im->unit[i].path);
#else
        int match = !strcmp(full,im->unit[i].path);
#endif
        if (match) { fclose(f); return im->unit[i].id; }
    }
    long length = fseek(f,0,SEEK_END) ? -1 : ftell(f);
    rewind(f);
    char* source = length >= 0 ? malloc((size_t)length+1) : NULL;
    if (!source || im->modules >= 256 || fread(source,1,length,f) != (size_t)length) {
        fprintf(stderr,"Cannot bundle %s (limit 256 modules)\n",full);
        free(source); fclose(f); im->failed=1; return -1;
    }
    fclose(f);
    source[length]=0;
    int i = im->modules++;
    strcpy(im->unit[i].path,full);
    Lexer* lex = lexer_new(source);
    Token* tokens = lexer_tokenize(lex);
    ASTNode* root=parse_file(tokens,lexer_token_count(lex),im->unit[i].path);
    im->unit[i].root=root;
    lexer_free(lex);
    free(source);
    return im->unit[i].id=enqueue(im,root);
}

static void emit_node(Image* im, int id) {
    FILE* out=im->out;
    ASTNode* n=im->nodes[id];
    fprintf(out,"{.type=%d,.line=%d,.col=%d,.file=",n->type,n->line,n->col);
    string(out,n->file);
    fputs(",.annotation=",out); string(out,n->annotation);
    fprintf(out,",.type_count=%d,.param_types=",n->type_count);
    names(out,n->param_types,n->type_count);
    if (n->type==NODE_IMPORT) {
        int d=dependency(im,n);
        if (d>=0) fprintf(out,",.dependency=&nodes[%d]",d);
    }
#define FIELD(k) fputs(",.data." #k "=",out)
#define STR(k) FIELD(k); string(out,n->data.k)
#define NUM(k) FIELD(k); fprintf(out,"%d",n->data.k)
#define PTR(k) FIELD(k); child(im,n->data.k)
#define LIST(k,c) FIELD(k); children(im,n->data.k,n->data.c)
#define NAMES(k,c) FIELD(k); names(out,n->data.k,n->data.c)
#define OP(k) fputs(",.compiled=" #k,out)
    switch (n->type) {
    case NODE_INT_LIT: OP(app_int); FIELD(int_val); fprintf(out,"(long long)%lluULL",(unsigned long long)n->data.int_val); break;
    case NODE_FLOAT_LIT: OP(app_float); FIELD(float_val); fprintf(out,"%a",n->data.float_val); break;
    case NODE_STRING_LIT: OP(app_text); STR(string_val); break;
    case NODE_BOOL_LIT: OP(app_bool); NUM(bool_val); break;
    case NODE_NULL_LIT: OP(app_null); break;
    case NODE_IDENTIFIER: OP(app_lookup); STR(identifier); break;
    case NODE_BINARY_OP: OP(eval_binary); NUM(binary.op); PTR(binary.left); PTR(binary.right); break;
    case NODE_UNARY_OP: OP(eval_unary); NUM(unary.op); PTR(unary.operand); break;
    case NODE_ASSIGN: OP(eval_assign); PTR(assign.target); PTR(assign.value); NUM(assign.local); break;
    case NODE_COMPOUND_ASSIGN: OP(eval_compound_assign); NUM(compound.op); PTR(compound.target); PTR(compound.value); break;
    case NODE_LIST_LIT: OP(app_list); NUM(list.count); LIST(list.items,list.count); break;
    case NODE_DICT_LIT: OP(app_dict); NUM(dict.count); LIST(dict.keys,dict.count); LIST(dict.values,dict.count); break;
    case NODE_INDEX: OP(eval_index); PTR(index.object); PTR(index.index); break;
    case NODE_INDEX_ASSIGN: OP(eval_index_assign); PTR(index_assign.object); PTR(index_assign.idx); PTR(index_assign.value); break;
    case NODE_FUNC_DEF: OP(eval_func_def); STR(func_def.name); NUM(func_def.param_count); NAMES(func_def.params,func_def.param_count); PTR(func_def.body); break;
    case NODE_FUNC_CALL: OP(eval_func_call); PTR(call.callee); NUM(call.arg_count); LIST(call.args,call.arg_count); break;
    case NODE_METHOD_CALL: OP(eval_method_call); STR(method.method); PTR(method.object); NUM(method.arg_count); LIST(method.args,method.arg_count); break;
    case NODE_RETURN: OP(app_return); PTR(return_val); break;
    case NODE_IF: OP(eval_if); PTR(if_stmt.condition); PTR(if_stmt.then_block); PTR(if_stmt.else_block); break;
    case NODE_WHILE: OP(eval_while); PTR(while_loop.condition); PTR(while_loop.body); break;
    case NODE_FOR: OP(eval_for); PTR(for_loop.init); PTR(for_loop.condition); PTR(for_loop.increment); PTR(for_loop.body); break;
    case NODE_FOR_IN: OP(eval_for_in); STR(for_in.var_name); PTR(for_in.iterable); PTR(for_in.body); break;
    case NODE_BREAK: OP(app_break); break;
    case NODE_CONTINUE: OP(app_continue); break;
    case NODE_BLOCK: case NODE_PROGRAM:

        NUM(block.count); LIST(block.stmts,block.count); break;
    case NODE_IMPORT: OP(eval_import); PTR(import_path); break;
    case NODE_DEL: OP(eval_del); PTR(del_target); break;
    case NODE_TRY_CATCH: OP(eval_try_catch); PTR(try_catch.try_block); STR(try_catch.catch_var); PTR(try_catch.catch_block); break;
    case NODE_THROW: OP(eval_throw); PTR(throw_val); break;
    case NODE_CLASS_DEF: OP(eval_class_def); STR(class_def.name); STR(class_def.superclass); NUM(class_def.method_count);
        NAMES(class_def.method_names,class_def.method_count); LIST(class_def.method_bodies,class_def.method_count); break;
    default: im->failed=1; break;
    }
    fputs("},\n",out);
}

int app_emit(FILE* out, const char* path, ASTNode* program) {
    Image* im=calloc(1,sizeof(*im));
    if (!im) return 1;
    im->out=out;
    im->modules=1;
    im->unit[0].root=program;
#ifdef _WIN32
    if (!_fullpath(im->unit[0].path,path,4096)) im->failed=1;
#else
    if (!realpath(path,im->unit[0].path)) im->failed=1;
#endif
    enqueue(im,program);
    fputs("#include \"app_runtime.h\"\nextern ASTNode nodes[];\nASTNode nodes[]={\n",out);
    for (int i=0;i<im->used && !im->failed;i++) emit_node(im,i);
    fputs("};\n",out);
    for (int i=0;i<im->used;i++) {
        ASTNode* n=im->nodes[i];
        if (n->type!=NODE_PROGRAM && n->type!=NODE_BLOCK) continue;
        fprintf(out,"static Value* block%d(Interpreter* vm, ASTNode* n){\n",i);
        fputs("size_t frame=heap_frame(); Value* v=value_new_null();\n",out);
        for (int j=0;j<n->data.block.count;j++)
            fprintf(out,"heap_restore(frame); v=eval(vm,n->data.block.stmts[%d]); if(vm->signal) return v;\n",j);
        fputs("return v;}\n",out);
    }
    fputs("int main(int argc,char** argv){\n",out);
    for (int i=0;i<im->used;i++)
        if (im->nodes[i]->type==NODE_PROGRAM || im->nodes[i]->type==NODE_BLOCK)
            fprintf(out,"nodes[%d].compiled=block%d;\n",i,i);
    fputs("Interpreter* vm=interp_new();interp_set_argv(argc,argv);"
          "vm->chain[0]=nodes;vm->import_depth=1;eval(vm,nodes);interp_free(vm);return 0;}\n",out);
    for (int i=1;i<im->modules;i++) ast_free(im->unit[i].root);
    int failed=im->failed || ferror(out);
    free(im->nodes); free(im);
    return failed;
}
