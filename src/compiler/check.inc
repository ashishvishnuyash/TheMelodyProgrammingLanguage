/* Conservative local inference. Unknown dynamic expressions stay unchecked.
   No user code, imports or plugin initializers execute during this pass. */
typedef struct Fact {
    const char *name, *type, *annotation;
    ASTNode* function;
    struct Fact* next;
} Fact;
typedef struct {
    Fact* head;
    const char* result;
    int errors;
} Scope;
static Fact* lookup_fact(Scope* s,const char* name) {
    for (Fact* f=s->head;f;f=f->next) if (!strcmp(f->name,name)) return f;
    return NULL;
}
static void bind_fact(Scope* s,const char* name,const char* type,const char* annotation,ASTNode* function) {
    Fact* f=malloc(sizeof(*f));
    *f=(Fact){name,type,annotation,function,s->head};
    s->head=f;
}
static void pop_facts(Scope* s,Fact* until) {
    while (s->head!=until) {
        Fact* f=s->head;
        s->head=f->next;
        free(f);
    }
}
static int is_type(const char* t,const char* name) { return t && !strcmp(t,name); }
static void require_type(Scope* s,ASTNode* n,const char* want,const char* got) {
    if (!want || !got || *want=='@' || *got=='@' || !strcmp(want,got)) return;
    const char* standard[]={"int","float","bool","string","list","dict","function","bytes","null","object",NULL};
    for (int i=0;standard[i];i++) if (is_type(want,standard[i])) {
        fprintf(stderr,"%s:%d:%d: expected %s, inferred %s\n",n->file,n->line,n->col,want,got);
        s->errors++;
        break;
    }
}
static const char* infer(Scope* s,ASTNode* n);
static void branch(Scope* s,ASTNode* node) {
    Fact* mark=s->head;
    infer(s,node);
    pop_facts(s,mark);
}
static const char* infer(Scope* s,ASTNode* n) {
    if (!n) return NULL;
#define SUB(k) infer(s,n->data.k)
    switch (n->type) {
    case NODE_INT_LIT: return "int";
    case NODE_FLOAT_LIT: return "float";
    case NODE_BOOL_LIT: return "bool";
    case NODE_STRING_LIT: return "string";
    case NODE_NULL_LIT: return "null";
    case NODE_IDENTIFIER: {
        Fact* f=lookup_fact(s,n->data.identifier);
        return f ? f->type : NULL;
    }
    case NODE_LIST_LIT:
        for (int i=0;i<n->data.list.count;i++) SUB(list.items[i]);
        return "list";
    case NODE_DICT_LIT:
        for (int i=0;i<n->data.dict.count;i++) { SUB(dict.keys[i]); SUB(dict.values[i]); }
        return "dict";
    case NODE_BINARY_OP: {
        const char* a=SUB(binary.left);
        const char* b=SUB(binary.right);
        TokenType op=n->data.binary.op;
        if ((op>=TOK_EQ && op<=TOK_GTE) || op==TOK_DOUBLE_AMP || op==TOK_DOUBLE_PIPE) return "bool";
        if (is_type(a,"string") && (op==TOK_PLUS || op==TOK_STAR)) return "string";
        if (is_type(a,"list") && is_type(b,"list") && op==TOK_PLUS) return "list";
        if ((is_type(a,"float") || is_type(a,"int")) && (is_type(b,"float") || is_type(b,"int")))
            return is_type(a,"float") || is_type(b,"float") ? "float" : "int";
        return NULL;
    }
    case NODE_UNARY_OP: return n->data.unary.op==TOK_BANG ? "bool" : SUB(unary.operand);
    case NODE_ASSIGN: {
        const char* t=SUB(assign.value);
        const char* key=n->data.assign.target->data.identifier;
        Fact* old=n->data.assign.local ? NULL : lookup_fact(s,key);
        const char* annotation=old ? old->annotation : n->annotation;
        require_type(s,n,annotation,t);
        if (old) { old->type=annotation; old->function=NULL; }
        else bind_fact(s,key,annotation ? annotation : t,annotation,NULL);
        return t;
    }
    case NODE_COMPOUND_ASSIGN: SUB(compound.value); return NULL;
    case NODE_FUNC_DEF: {
        ASTNode* body=n->data.func_def.body;
        bind_fact(s,n->data.func_def.name,"function",NULL,n);
        Fact* mark=s->head;
        const char* saved=s->result;
        s->result=body->annotation;
        for (int i=0;i<n->data.func_def.param_count;i++) {
            const char* type=body->param_types[i];
            bind_fact(s,n->data.func_def.params[i],type,type,NULL);
        }
        SUB(func_def.body);
        pop_facts(s,mark);
        s->result=saved;
        return "function";
    }
    case NODE_FUNC_CALL: {
        ASTNode* callee=n->data.call.callee;
        Fact* f=callee->type==NODE_IDENTIFIER ? lookup_fact(s,callee->data.identifier) : NULL;
        ASTNode* fn=f ? f->function : NULL;
        if (fn && fn->data.func_def.param_count!=n->data.call.arg_count) {
            fprintf(stderr,"%s:%d:%d: %s expects %d argument%s, got %d\n",n->file,n->line,n->col,
                    f->name,fn->data.func_def.param_count,fn->data.func_def.param_count==1 ? "" : "s",n->data.call.arg_count);
            s->errors++; fn=NULL;
        }
        ASTNode* body=fn ? fn->data.func_def.body : NULL;
        const char* generic=NULL;
        for (int i=0;i<n->data.call.arg_count;i++) {
            const char* arg=SUB(call.args[i]);
            if (!body) continue;
            const char* want=body->param_types[i];
            if (is_type(want,"@type")) {
                if (!generic) generic=arg;
                want=generic;
            }
            require_type(s,n->data.call.args[i],want,arg);
        }
        return body ? (is_type(body->annotation,"@type") ? generic : body->annotation) : NULL;
    }
    case NODE_RETURN: require_type(s,n,s->result,SUB(return_val)); return NULL;
    case NODE_PROGRAM: case NODE_BLOCK:
        for (int i=0;i<n->data.block.count;i++) SUB(block.stmts[i]);
        break;
    case NODE_IF: SUB(if_stmt.condition); branch(s,n->data.if_stmt.then_block); branch(s,n->data.if_stmt.else_block); break;
    case NODE_WHILE: SUB(while_loop.condition); branch(s,n->data.while_loop.body); break;
    case NODE_FOR: SUB(for_loop.init); SUB(for_loop.condition); SUB(for_loop.increment); branch(s,n->data.for_loop.body); break;
    case NODE_FOR_IN: SUB(for_in.iterable); bind_fact(s,n->data.for_in.var_name,NULL,NULL,NULL); branch(s,n->data.for_in.body); break;
    case NODE_TRY_CATCH: branch(s,n->data.try_catch.try_block); branch(s,n->data.try_catch.catch_block); break;
    case NODE_CLASS_DEF:
        for (int i=0;i<n->data.class_def.method_count;i++) branch(s,n->data.class_def.method_bodies[i]);
        break;
    case NODE_METHOD_CALL:
        SUB(method.object);
        for (int i=0;i<n->data.method.arg_count;i++) SUB(method.args[i]);
        break;
    case NODE_INDEX: SUB(index.object); SUB(index.index); break;
    case NODE_INDEX_ASSIGN: SUB(index_assign.object); SUB(index_assign.idx); SUB(index_assign.value); break;
    case NODE_THROW: SUB(throw_val); break;
    default: break;
    }
#undef SUB
    return NULL;
}
int native_check(const char* source,const char* path) {
    Lexer* lex=lexer_new(source);
    Token* tokens=lexer_tokenize(lex);
    ASTNode* program=parse_file(tokens,lexer_token_count(lex),path);
    Scope scope={0};
    infer(&scope,program);
    pop_facts(&scope,NULL);
    ast_free(program);
    lexer_free(lex);
    return scope.errors!=0;
}
