/* Typed expressions lower to C. C ABI exports are freestanding scalar functions. */
#include "native.h"
#include "parser.h"
#include <setjmp.h>
#include <fcntl.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <io.h>
#include <process.h>
#else
#include <unistd.h>
#include <sys/wait.h>
#include <strings.h>
#endif

#include "check.inc"

#define MAX_NAMES 1024

typedef enum { INT_T, FLOAT_T, BOOL_T, TEXT_T, LIST_T, RECORD_T } Kind;
typedef struct {
    Kind kind, element;
    ASTNode* shape;
} Type;

typedef struct {
    Type types[MAX_NAMES];
    const char* names[MAX_NAMES];
    int count;
} Names;

typedef struct {
    FILE* out;
    jmp_buf error;
    Env* builtins;
    Names functions, globals, locals;
    ASTNode* definitions[MAX_NAMES];
    int in_function, depth, loops, library, next_loop;
    Kind returns;
} Compiler;

static _Noreturn void reject(Compiler* c, ASTNode* n, const char* reason) {
    fprintf(stderr, "Native build, line %d: %s. Use 'melody run' for full language support.\n",
            n->line, reason);
    longjmp(c->error, 1);
}

static int find(const Names* names, const char* key) {
    for (int i = 0; i < names->count; i++)
        if (!strcmp(names->names[i], key)) return i;
    return -1;
}

static int declare(Compiler* c, Names* table, ASTNode* n, const char* name) {
    if (table->count == MAX_NAMES) reject(c, n, "Too many names in this scope");
    if (find(table, name) >= 0 || find(&c->functions, name) >= 0 || env_has(c->builtins, name))
        reject(c, n, "Duplicate name or shadowed function");
    table->names[table->count] = name;
    return table->count++;
}

static Names* variables(Compiler* c) {
    return c->in_function ? &c->locals : &c->globals;
}

static int calls(ASTNode* n, const char* name) {
    return n->type == NODE_FUNC_CALL && n->data.call.callee->type == NODE_IDENTIFIER &&
           !strcmp(n->data.call.callee->data.identifier, name);
}

static const char* operator_text(TokenType op) {
    switch (op) {
        case TOK_PLUS: case TOK_PLUS_EQ: return "+";
        case TOK_MINUS: case TOK_MINUS_EQ: return "-";
        case TOK_STAR: case TOK_STAR_EQ: return "*";
        case TOK_AMPERSAND: return "&";
        case TOK_PIPE: return "|";
        case TOK_CARET: return "^";
        case TOK_LT: return "<";
        case TOK_GT: return ">";
        case TOK_LTE: return "<=";
        case TOK_GTE: return ">=";
        case TOK_EQ: return "==";
        case TOK_NEQ: return "!=";
        case TOK_DOUBLE_AMP: return "&&";
        case TOK_DOUBLE_PIPE: return "||";
        default: return NULL;
    }
}

/* A typed expression IR retains the source and resolved slot for diagnostics
   and emission. Record shapes and array element types are fixed at binding. */
typedef struct {
    ASTNode* source;
    Type type;
    int slot;
} Expression;

static Kind annotation(Compiler* c, ASTNode* n, const char* type) {
    if (!type || !strcmp(type, "int")) return INT_T;
    if (!strcmp(type, "float")) return FLOAT_T;
    if (!strcmp(type, "bool")) return BOOL_T;
    if (!strcmp(type, "string")) return TEXT_T;
    if (!strcmp(type, "list")) return LIST_T;
    if (!strcmp(type, "dict")) return RECORD_T;
    reject(c, n, "Unknown type");
}
static const char* cname(Kind t) {
    static const char* const names[] = {"I", "double", "int", "const char*", "I*", "struct"};
    return names[t];
}
static int numeric(Kind t) { return t == INT_T || t == FLOAT_T; }

static Expression lower(Compiler* c, ASTNode* n) {
    Expression e = {.source = n, .slot = -1};
    switch (n->type) {
        case NODE_INT_LIT: break;
        case NODE_FLOAT_LIT: e.type.kind = FLOAT_T; break;
        case NODE_BOOL_LIT: e.type.kind = BOOL_T; break;
        case NODE_STRING_LIT: e.type.kind = TEXT_T; break;
        case NODE_IDENTIFIER:
            e.slot = find(variables(c), n->data.identifier);
            if (e.slot < 0) reject(c, n, "Unbound variable or captured global");
            e.type = variables(c)->types[e.slot];
            break;
        case NODE_UNARY_OP: {
            Kind k = lower(c, n->data.unary.operand).type.kind;
            if (k > BOOL_T || (k == BOOL_T && n->data.unary.op != TOK_BANG) ||
                (n->data.unary.op == TOK_TILDE && k != INT_T)) reject(c, n, "Invalid unary operand");
            e.type.kind = n->data.unary.op == TOK_BANG ? BOOL_T : k;
            break;
        }
        case NODE_BINARY_OP: {
            Kind a = lower(c, n->data.binary.left).type.kind;
            Kind b = lower(c, n->data.binary.right).type.kind;
            TokenType op = n->data.binary.op;
            int logic = op == TOK_DOUBLE_AMP || op == TOK_DOUBLE_PIPE;
            int compare = op >= TOK_EQ && op <= TOK_GTE;
            if ((!numeric(a) || !numeric(b)) && !(logic && a <= BOOL_T && b <= BOOL_T) &&
                !((op == TOK_EQ || op == TOK_NEQ) && a == b && (a == TEXT_T || a == BOOL_T)))
                reject(c, n, "Invalid operands for native operator");
            if (a == FLOAT_T || b == FLOAT_T) {
                if (!logic && !compare && op != TOK_PLUS && op != TOK_MINUS && op != TOK_STAR && op != TOK_SLASH)
                    reject(c, n, "Unsupported float operation");
                e.type.kind = FLOAT_T;
            }
            if (logic || compare) e.type.kind = BOOL_T;
            break;
        }
        case NODE_FUNC_CALL: {
            if (calls(n, "len") && n->data.call.arg_count == 1) {
                Kind t = lower(c, n->data.call.args[0]).type.kind;
                if (t < TEXT_T || c->library) reject(c, n, "Expected text or collection");
                break;
            }
            ASTNode* f = n->data.call.callee;
            if (f->type != NODE_IDENTIFIER || (e.slot = find(&c->functions, f->data.identifier)) < 0)
                reject(c, n, "Unknown or indirect native call");
            ASTNode* fn = c->definitions[e.slot];
            ASTNode* body = fn->data.func_def.body;
            if (fn->data.func_def.param_count != n->data.call.arg_count)
                reject(c, n, "Wrong argument count");
            for (int i = 0; i < n->data.call.arg_count; i++)
                if (lower(c, n->data.call.args[i]).type.kind != annotation(c, fn, body->param_types[i]))
                    reject(c, n, "Argument type mismatch");
            e.type.kind = annotation(c, fn, body->annotation);
            break;
        }
        case NODE_LIST_LIT:
            if (!n->data.list.count) reject(c, n, "Cannot infer an empty array");
            e.type = (Type){LIST_T, lower(c, n->data.list.items[0]).type.kind, n};
            for (int i = 0; i < n->data.list.count; i++)
                if (e.type.element > TEXT_T || lower(c,n->data.list.items[i]).type.kind != e.type.element)
                    reject(c, n, "Expected homogeneous array");
            break;
        case NODE_DICT_LIT:
            e.type = (Type){RECORD_T, INT_T, n};
            if (!n->data.dict.count) reject(c, n, "Expected nonempty record");
            for (int i = 0; i < n->data.dict.count; i++) {
                if (n->data.dict.keys[i]->type != NODE_STRING_LIT ||
                    lower(c,n->data.dict.values[i]).type.kind > TEXT_T)
                    reject(c, n, "Expected string keys and scalar fields");
                for (int j = 0; j < i; j++)
                    if (!strcmp(n->data.dict.keys[i]->data.string_val,n->data.dict.keys[j]->data.string_val))
                        reject(c, n, "Duplicate field");
            }
            break;
        case NODE_INDEX: {
            Type obj = lower(c, n->data.index.object).type;
            ASTNode* key = n->data.index.index;
            if (obj.kind == LIST_T && lower(c,key).type.kind == INT_T) {
                e.type.kind = obj.element;
                break;
            }
            if (obj.kind != RECORD_T || key->type != NODE_STRING_LIT) reject(c, n, "Expected array index or literal field name");
            for (int i = 0; i < obj.shape->data.dict.count; i++) {
                if (!strcmp(key->data.string_val, obj.shape->data.dict.keys[i]->data.string_val)) {
                    e.slot = i;
                    e.type = lower(c, obj.shape->data.dict.values[i]).type;
                    break;
                }
            }
            if (e.slot < 0) reject(c, n, "Unknown field");
            break;
        }
        default: reject(c, n, "Unsupported native expression");
    }
    if (c->library && e.type.kind >= TEXT_T) reject(c, n, "Exports require scalar numeric or boolean types");
    return e;
}

static void expr(Compiler* c, ASTNode* n, int condition) {
    FILE* out = c->out;
    Expression e = lower(c, n);
    if (condition && e.type.kind > BOOL_T) reject(c, n, "Expected scalar condition");
    switch (n->type) {
        case NODE_INT_LIT: fprintf(out, "%lldLL", n->data.int_val); return;
        case NODE_FLOAT_LIT: fprintf(out, "%a", n->data.float_val); return;
        case NODE_BOOL_LIT: fprintf(out, "%d", n->data.bool_val); return;
        case NODE_STRING_LIT:
            fputc('"', out);
            for (unsigned char* p = (unsigned char*)n->data.string_val; *p; p++) fprintf(out, "\\%03o", *p);
            fputc('"', out);
            return;
        case NODE_IDENTIFIER: fprintf(out, "v%d", e.slot); return;
        case NODE_INDEX: {
            Type obj = lower(c, n->data.index.object).type;
            expr(c, n->data.index.object, 0);
            if (obj.kind == RECORD_T) fprintf(out, ".m%d", e.slot);
            else {
                fputs("[idx(", out);
                expr(c, n->data.index.index, 0);
                fprintf(out, ",%d)]", obj.shape->data.list.count);
            }
            return;
        }
        case NODE_FUNC_CALL: {
            if (calls(n, "len")) {
                ASTNode* arg = n->data.call.args[0];
                Type t = lower(c,arg).type;
                if (t.kind == TEXT_T) { fputs("((I)strlen(",out); expr(c,arg,0); fputs("))",out); }
                else fprintf(out,"%dLL", t.kind == RECORD_T ? t.shape->data.dict.count : t.shape->data.list.count);
                return;
            }
            fprintf(out, "mdy_%s(", c->functions.names[e.slot]);
            for (int i = 0; i < n->data.call.arg_count; i++) {
                if (i) fputc(',', out);
                expr(c, n->data.call.args[i], 0);
            }
            fputc(')',out);
            return;
        }
        case NODE_UNARY_OP: {
            TokenType op = n->data.unary.op;
            fprintf(out, "(%c(", op == TOK_MINUS ? '-' : op == TOK_PLUS ? '+' : op == TOK_TILDE ? '~' : '!');
            expr(c, n->data.unary.operand, 0);
            fputs("))", out);
            return;
        }
        case NODE_BINARY_OP: {
            TokenType op = n->data.binary.op;
            int division = op == TOK_PERCENT || op == TOK_SLASH || op == TOK_FLOOR_DIV;
            int text = lower(c, n->data.binary.left).type.kind == TEXT_T;
            const char* symbol = operator_text(op);
            if (!symbol && !division) reject(c, n, "Unsupported numeric operator");
            fputs(text ? "(strcmp(" : division ? (e.type.kind == FLOAT_T ? "fdivide(" : "divide(") : "(", out);
            expr(c,n->data.binary.left,0);
            fprintf(out, " %s ", division || text ? "," : symbol);
            expr(c,n->data.binary.right,0);
            if (division && e.type.kind == INT_T) fprintf(out,", %d, %d",op == TOK_PERCENT,n->line);
            if (text) fprintf(out, ") %s 0",symbol);
            fputc(')',out);
            return;
        }
        default: reject(c,n,"Bind a collection literal before use");
    }
}

static void collection(Compiler* c, ASTNode* n, int id, Type t) {
    int array = t.kind == LIST_T;
    int size = array ? n->data.list.count : n->data.dict.count;
    if (array) fprintf(c->out, "%s v%d[%d]", cname(t.element), id, size);
    else {
        fputs("struct {",c->out);
        for (int i = 0; i < size; i++)
            fprintf(c->out,"%s m%d;",cname(lower(c,n->data.dict.values[i]).type.kind),i);
        fprintf(c->out,"} v%d",id);
    }
    fputs(" = {",c->out);
    for (int i = 0; i < size; i++) {
        if (i) fputc(',',c->out);
        expr(c,array ? n->data.list.items[i] : n->data.dict.values[i],0);
    }
    fputc('}',c->out);
}

static void assign(Compiler* c, ASTNode* n) {
    if (n->type != NODE_ASSIGN && n->type != NODE_COMPOUND_ASSIGN)
        reject(c, n, "Expected an assignment");
    int simple = n->type == NODE_ASSIGN;
    ASTNode* target = simple ? n->data.assign.target : n->data.compound.target;
    if (target->type != NODE_IDENTIFIER) reject(c, n, "Expected a variable");
    const char* name = target->data.identifier;
    Names* vars = variables(c);
    int id = find(vars, name);
    int fresh = id < 0;
    ASTNode* rhs = simple ? n->data.assign.value : n->data.compound.value;
    int input = !c->in_function && simple && calls(rhs,"int") && rhs->data.call.arg_count == 1 &&
                calls(rhs->data.call.args[0],"input") && !rhs->data.call.args[0]->data.call.arg_count;
    Type t = input ? (Type){.kind=INT_T} : lower(c,rhs).type;
    if (n->annotation && annotation(c,n,n->annotation) != t.kind) reject(c,n,"Variable type mismatch");
    if (fresh) {
        if (!simple || c->depth) reject(c,n,"Initialize before branching or looping");
        if (c->in_function && !n->data.assign.local && find(&c->globals,name) >= 0)
            reject(c,n,"Use let to declare a local");
        id = declare(c,vars,n,name);
        vars->types[id] = t;
        if (t.kind >= LIST_T) {
            if (rhs != t.shape) reject(c,n,"Array and record aliases need the interpreter");
            collection(c,rhs,id,t);
            return;
        }
        fprintf(c->out,"%s ",cname(t.kind));
    } else if (t.kind >= LIST_T || vars->types[id].kind != t.kind) reject(c,n,"Assignment changes native type");
    fprintf(c->out,"v%d = ",id);
    if (input) fputs("read_int()",c->out);
    else if (simple) expr(c,rhs,0);
    else {
        if (!numeric(t.kind)) reject(c,n,"Numeric assignment expected");
        TokenType op = n->data.compound.op;
        const char* text = operator_text(op);
        if (text) fprintf(c->out,"v%d %s ",id,text);
        else if (t.kind == FLOAT_T) {
            if (op != TOK_SLASH_EQ) reject(c,n,"Unsupported float assignment");
            fprintf(c->out,"fdivide(v%d,",id);
        } else fprintf(c->out,"divide(v%d,",id);
        expr(c,rhs,0);
        if (!text) {
            if (t.kind == INT_T) fprintf(c->out,",%d,%d",op==TOK_PERCENT_EQ,n->line);
            fputc(')',c->out);
        }
    }
}

static void statement(Compiler* c, ASTNode* n) {
    FILE* out = c->out;
    switch (n->type) {
        case NODE_BLOCK:
            for (int i = 0; i < n->data.block.count; i++)
                statement(c, n->data.block.stmts[i]);
            return;
        case NODE_ASSIGN: case NODE_COMPOUND_ASSIGN:
            assign(c, n);
            fputs(";\n", out);
            return;
        case NODE_RETURN:
            if (!c->in_function) reject(c, n, "Return outside function");
            if (lower(c,n->data.return_val).type.kind != c->returns) reject(c,n,"Return type mismatch");
            fputs("return ", out);
            expr(c, n->data.return_val, 0);
            fputs(";\n", out);
            return;
        case NODE_IF:
            fputs("if (", out);
            expr(c, n->data.if_stmt.condition, 1);
            fputs(") {\n", out);
            c->depth++;
            statement(c, n->data.if_stmt.then_block);
            if (n->data.if_stmt.else_block) {
                fputs("} else {\n", out);
                statement(c, n->data.if_stmt.else_block);
            }
            c->depth--;
            fputs("}\n", out);
            return;
        case NODE_INDEX_ASSIGN: {
            ASTNode* obj = n->data.index_assign.object;
            Type t = lower(c,obj).type;
            if (t.kind != LIST_T || obj->type != NODE_IDENTIFIER ||
                lower(c,n->data.index_assign.idx).type.kind != INT_T ||
                lower(c,n->data.index_assign.value).type.kind != t.element) reject(c,n,"Invalid array assignment");
            expr(c,obj,0);
            fputs("[idx(",out);
            expr(c,n->data.index_assign.idx,0);
            fprintf(out,",%d)] = ",t.shape->data.list.count);
            expr(c,n->data.index_assign.value,0);
            fputs(";\n",out);
            return;
        }
        case NODE_FOR_IN: {
            ASTNode* range = n->data.for_in.iterable;
            if (!calls(range,"range") || range->data.call.arg_count < 1 || range->data.call.arg_count > 3)
                reject(c,n,"Expected range with one to three arguments");
            int argc = range->data.call.arg_count, uid = c->next_loop++;
            for (int i = 0; i < argc; i++) {
                ASTNode* arg = range->data.call.args[i];
                if (lower(c,arg).type.kind != INT_T) reject(c,n,"Integer range required");
                fprintf(out,"I r%d_%d = ",uid,i);
                expr(c,arg,0);
                fputs(";\n",out);
            }
            const char* name = n->data.for_in.var_name;
            Names* vars = variables(c);
            int slot = find(vars,name);
            int fresh = slot < 0;
            if (fresh) {
                if (c->in_function && find(&c->globals,name) >= 0) reject(c,n,"Range variable shadows global");
                slot = declare(c,vars,n,name);
                vars->types[slot] = (Type){.kind=INT_T};
                fprintf(out,"{ I v%d;\n",slot);
            } else if (vars->types[slot].kind != INT_T) reject(c,n,"Expected integer loop variable");
            fputs("{ I start = ",out);
            if (argc == 1) fputs("0",out); else fprintf(out,"r%d_0",uid);
            fprintf(out,", end = r%d_%d, step = ",uid,argc==1?0:1);
            if (argc == 3) fprintf(out,"r%d_2",uid); else fputs("1",out);
            fprintf(out,"; if (!step) __builtin_trap();\n"
                "for (I cursor=start;step>0 ? cursor<end : cursor>end;cursor=advance(cursor,step,end)) { v%d=cursor;\n",slot);
            c->depth++; c->loops++;
            statement(c,n->data.for_in.body);
            c->loops--; c->depth--;
            fputs("}}\n",out);
            if (fresh) { vars->count--; fputs("}\n",out); }
            return;
        }
        case NODE_WHILE: case NODE_FOR: {
            int counted = n->type == NODE_FOR;
            if (counted) {
                assign(c, n->data.for_loop.init);
                fputs(";\n", out);
            }
            fputs("for (; ", out);
            expr(c, counted ? n->data.for_loop.condition : n->data.while_loop.condition, 1);
            fputs("; ", out);
            c->depth++;
            c->loops++;
            if (counted) assign(c, n->data.for_loop.increment);
            fputs(") {\n", out);
            statement(c, counted ? n->data.for_loop.body : n->data.while_loop.body);
            c->loops--;
            c->depth--;
            fputs("}\n", out);
            return;
        }
        case NODE_BREAK: case NODE_CONTINUE:
            if (!c->loops) reject(c, n, "Loop control outside loop");
            fputs(n->type == NODE_BREAK ? "break;\n" : "continue;\n", out);
            return;
        case NODE_FUNC_CALL:
            if (!calls(n, "print") || c->in_function)
                reject(c, n, "Only print statements outside functions are supported");
            for (int i = 0; i < n->data.call.arg_count; i++) {
                ASTNode* arg = n->data.call.args[i];
                if (i) fputs("putchar(' ');\n", out);
                Kind kind = lower(c,arg).type.kind;
                if (kind > TEXT_T) reject(c,arg,"Print individual fields or elements");
                fputs(kind == TEXT_T ? "puts_text(" : kind == BOOL_T ? "puts_bool(" :
                      kind == FLOAT_T ? "printf(\"%g\", (double)(" : "printf(\"%lld\", (I)(", out);
                expr(c,arg,0);
                fputs(kind == TEXT_T || kind == BOOL_T ? ");\n" : "));\n",out);
            }
            fputs("putchar('\\n');\n", out);
            return;
        default: reject(c, n, "Unsupported native statement");
    }
}

static void signature(Compiler* c, ASTNode* fn) {
    ASTNode* body = fn->data.func_def.body;
    int argc = fn->data.func_def.param_count;
    if (argc > MAX_NAMES) reject(c,fn,"Too many parameters");
    c->returns = annotation(c,fn,body->annotation);
    if (c->returns > BOOL_T) reject(c,fn,"Expected a scalar return type");
    fprintf(c->out,"%s%s mdy_%s(",c->library ? "" : "static ",cname(c->returns),fn->data.func_def.name);
    if (!argc) fputs("void",c->out);
    for (int i = 0; i < argc; i++) {
        Kind k = annotation(c,fn,body->param_types[i]);
        if (k > BOOL_T) reject(c,fn,"Expected a scalar parameter");
        c->locals.types[i] = (Type){.kind=k};
        fprintf(c->out,"%s%s v%d",i ? ", " : "",cname(k),i);
    }
    fputc(')',c->out);
}

static int generate(Compiler* c, ASTNode* program) {
    if (setjmp(c->error)) return 1;
    FILE* out = c->out;
    fputs("typedef long long I;\n"
          "static I advance(I i,I by,I end) { I n; return __builtin_add_overflow(i,by,&n) ? end : n; }\n"
          "static double fdivide(double a,double b){ if(!b) __builtin_trap(); return a/b; }\n",out);
    if (c->library) {
        fputs("static I divide(I a,I b,int rem,int line){(void)line;"
              "if(!b||(a==(-9223372036854775807LL-1)&&b==-1)) __builtin_trap(); return rem?a%b:a/b;}\n",out);
    } else {
    fputs("#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n"
          "#include <errno.h>\n#include <limits.h>\n"
          "static void puts_text(const char* s){ fputs(s,stdout); }\n"
          "static void puts_bool(int v){ fputs(v?\"true\":\"false\",stdout); }\n"
          "static I idx(I i,I n){ if(i<0)i+=n; if(i<0 || i>=n)exit(1); return i; }\n"
          "static I divide(I a, I b, int rem, int line) {\n"
          " if (!b || (a == LLONG_MIN && b == -1)) {\n"
          "  fprintf(stderr, \"Invalid integer division at line %d\\n\", line); exit(1); }\n"
          " return rem ? a % b : a / b;\n}\n"
          "static I read_int(void) {\n"
          " char s[4096], *end;\n"
          " if (!fgets(s, sizeof s, stdin)) exit(1);\n"
          " s[strcspn(s, \"\\r\\n\")] = 0; errno = 0;\n"
          " I n = strtoll(s, &end, 10);\n"
          " if (errno || end == s || *end) { fputs(\"Expected integer\\n\", stderr); exit(1); }\n"
          " return n;\n}\n", out);

    }
    ASTNode** stmts = program->data.block.stmts;
    int count = program->data.block.count;
    int first = 0;
    while (first < count && stmts[first]->type == NODE_FUNC_DEF) {
        ASTNode* fn = stmts[first++];
        int id = declare(c, &c->functions, fn, fn->data.func_def.name);
        c->definitions[id] = fn;
        signature(c, fn);
        fputs(";\n", out);
    }
    if (c->library) {
        if (!first || first != count) reject(c,program,"Export files may only contain named functions");
    } else {
        fputs("int main(void) {\n",out);
        for (int i = first; i < count; i++) statement(c, stmts[i]);
        fputs("return 0;\n}\n",out);
    }
    c->in_function = 1;
    for (int i = 0; i < c->functions.count; i++) {
        ASTNode* fn = c->definitions[i];
        ASTNode* body = fn->data.func_def.body;
        int size = body->data.block.count;
        if (!size || body->data.block.stmts[size - 1]->type != NODE_RETURN)
            reject(c, fn, "End each function with an explicit return");
        c->locals.count = 0;
        for (int j = 0; j < fn->data.func_def.param_count; j++)
            declare(c, &c->locals, fn, fn->data.func_def.params[j]);
        signature(c, fn);
        fputs(" {\n", out);
        statement(c, body);
        fputs("}\n", out);
    }
    return ferror(out) != 0;
}

/* Do not pass paths through a command shell. */
static int compile(const char* file, const char* output, int app, int llvm) {
    const char* args[90];
    int k=0;
#ifdef _WIN32
    const char* zig = _access("build/toolchain/ziglang/zig.exe",0)==0 ? "build/toolchain/ziglang/zig.exe" : "zig";
    char* quoted=malloc(strlen(output)+3);
    if (!quoted) return 1;
    sprintf(quoted,"\"%s\"",output);
    output=quoted;
#else
    const char* zig="zig";
#endif
    args[k++]=llvm ? zig : "gcc";
    if (llvm) args[k++]="cc";
    args[k++]="-std=c11"; args[k++]=app ? "-O2" : "-O3"; args[k++]="-fwrapv";
    args[k++]=file; args[k++]="-o"; args[k++]=output;
    if (app) {
        const char* runtime[]={
            "-Isrc/core","-Isrc/frontend","-Isrc/runtime","-Isrc/stdlib","-Isrc/compiler",
            "src/core/value.c","src/core/env.c","src/core/heap.c","src/core/plugin.c",
            "src/frontend/parser.c","src/frontend/lexer.c","src/stdlib/net.c",
            "src/stdlib/os_module.c","src/stdlib/time_module.c","src/stdlib/path_module.c",
            "src/stdlib/http_module.c","src/stdlib/sqlite_module.c","src/stdlib/cli_module.c",
            "src/stdlib/regex_engine.c","src/stdlib/regex_module.c","src/stdlib/crypto_module.c",
            "src/stdlib/uuid_module.c","src/stdlib/url_module.c","src/stdlib/log_module.c",
            "src/stdlib/env_module.c","src/stdlib/ui_module.c","build/obj/sqlite3.o","-lm",
#ifdef _WIN32
            "-static","-lwinpthread","-lws2_32","-luser32","-lgdi32","-lole32",
#else
            "-D_DEFAULT_SOURCE","-D_POSIX_C_SOURCE=200809L","-ldl","-lpthread",
#endif
            NULL
        };
        for (int i=0;runtime[i];i++) args[k++]=runtime[i];
    }
    args[k]=NULL;
#ifdef _WIN32
    intptr_t status=_spawnvp(_P_WAIT,args[0],args);
    free(quoted);
    return status != 0;
#else
    pid_t pid=fork();
    if (pid<0) return 1;
    if (!pid) { execvp(args[0],(char* const*)args); _exit(127); }
    int status;
    return waitpid(pid,&status,0)<0 || !WIFEXITED(status) || WEXITSTATUS(status);
#endif
}

int native_build(const char* source, const char* path, const char* output, Env* builtins, int app, int llvm) {
    const char* ext = strrchr(output, '.');
#ifdef _WIN32
    int source_file = ext && (!_stricmp(ext, ".mdy") || !_stricmp(ext, ".c"));
#else
    int source_file = ext && (!strcasecmp(ext, ".mdy") || !strcasecmp(ext, ".c"));
#endif
    if (!*output || *output == '-' || *output == '@' || strchr(output, '"') ||
        output[strlen(output) - 1] == '\\' || source_file) {
        fprintf(stderr, "Invalid executable output path\n");
        return 1;
    }
    Lexer* lex = lexer_new(source);
    Token* tokens = lexer_tokenize(lex);
    ASTNode* program = parse_file(tokens, lexer_token_count(lex), path);
    lexer_free(lex);
    char file[64];
#ifdef _WIN32
    snprintf(file, sizeof file, ".melody-%d.c", _getpid());
    int fd = _open(file, _O_CREAT | _O_EXCL | _O_WRONLY | _O_BINARY, _S_IREAD | _S_IWRITE);
#else
    snprintf(file, sizeof file, ".melody-%ld.c", (long)getpid());
    int fd = open(file, O_CREAT | O_EXCL | O_WRONLY, 0600);
#endif
    FILE* out = fd < 0 ? NULL : fdopen(fd, "w");
    int failed = 1;
    if (out) {
        Compiler compiler = {.out = out, .builtins = builtins};
        failed = app ? app_emit(out,path,program) : generate(&compiler, program);
        if (fclose(out)) failed = 1;
        if (!failed && compile(file, output, app, llvm)) {
            fprintf(stderr, "Build failed. Check the compiler, project root and output directory.\n");
            failed = 1;
        }
    } else {
        if (fd >= 0) close(fd);
        perror("Cannot create temporary C file");
    }
    if (fd >= 0) remove(file);
    ast_free(program);
    return failed;
}

int native_export(const char* source, Env* builtins) {
    Lexer* lex = lexer_new(source);
    Token* tokens = lexer_tokenize(lex);
    ASTNode* program = parse(tokens, lexer_token_count(lex));
    Compiler c = {.out=stdout, .builtins=builtins, .library=1};
    int result = generate(&c, program);
    ast_free(program);
    lexer_free(lex);
    return result;
}
