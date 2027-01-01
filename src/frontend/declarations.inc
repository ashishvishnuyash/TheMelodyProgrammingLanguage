/* Contextual syntax lowers to existing expressions and blocks so all
   execution modes share evaluation order, source locations and ownership. */
static int word(Parser* p,const char* name) {
    return check(p,TOK_IDENTIFIER) && !strcmp(current(p)->value,name);
}
static void invalid_decl(Parser* p,const char* message) {
    fprintf(stderr,"%s:%d:%d: %s\n",source_name ? source_name : "<input>",
        current_line(p),current(p)->col,message);
    exit(EXIT_FAILURE);
}
static ASTNode* parse_schema(Parser* p) {
    int contract=word(p,"interface");
    int line=advance(p)->line;
    Token* name=expect(p,TOK_IDENTIFIER);
    expect(p,TOK_LBRACE);
    ASTNode** keys=malloc(sizeof(*keys));
    ASTNode** vals=malloc(sizeof(*vals));
    keys[0]=node_string(line,"@schema");
    vals[0]=node_string(line,contract?"interface":"enum");
    int size=1;
    do {
        Token* field=expect(p,TOK_IDENTIFIER);
        for (int i=1;i<size;i++) if (!strcmp(keys[i]->data.string_val,field->value))
            invalid_decl(p,"Duplicate member");
        keys=realloc(keys,sizeof(*keys)*(size+1));
        vals=realloc(vals,sizeof(*vals)*(size+1));
        keys[size]=node_string(field->line,field->value);
        if (contract) {
            expect(p,TOK_COLON);
            vals[size]=node_string(field->line,expect(p,TOK_IDENTIFIER)->value);
        } else {
            size_t cap=strlen(name->value)+strlen(field->value)+2;
            char* tag=malloc(cap);
            snprintf(tag,cap,"%s.%s",name->value,field->value);
            vals[size]=node_string(field->line,tag);
            free(tag);
        }
        size++;
    } while (match(p,TOK_COMMA) && !check(p,TOK_RBRACE));
    expect(p,TOK_RBRACE);
    ASTNode* result=node_assign(line,node_identifier(line,name->value),node_dict_lit(line,keys,vals,size));
    result->data.assign.local=1;
    return result;
}
static int is_match_statement(Parser* p) {
    if (!word(p,"match") || peek_tok(p)->type!=TOK_LPAREN) return 0;
    int depth=0;
    for (int k=p->pos+1;k+1<p->count;k++) {
        if (p->tokens[k].type==TOK_LPAREN) depth++;
        if (p->tokens[k].type==TOK_RPAREN && !--depth)
            return p->tokens[k+1].type==TOK_LBRACE;
    }
    return 0;
}
static ASTNode* parse_match(Parser* p) {
    char temp[48];
    snprintf(temp,sizeof temp,"@match%d",p->pos);
    int line=advance(p)->line;
    expect(p,TOK_LPAREN);
    ASTNode** stmts=calloc(2,sizeof(*stmts));
    stmts[0]=node_assign(line,node_identifier(line,temp),parse_expression(p));
    stmts[0]->data.assign.local=1;
    expect(p,TOK_RPAREN); expect(p,TOK_LBRACE);
    ASTNode** tail=&stmts[1];
    if (!word(p,"case")) invalid_decl(p,"Expected case");
    while (word(p,"case")) {
        int at=advance(p)->line;
        ASTNode* pattern=parse_expression(p);
        ASTNode* condition=node_binary(at,TOK_EQ,node_identifier(at,temp),pattern);
        *tail=node_if(at,condition,parse_block(p),NULL);
        tail=&(*tail)->data.if_stmt.else_block;
    }
    if (match(p,TOK_ELSE)) *tail=parse_block(p);
    expect(p,TOK_RBRACE);
    return node_block(line,stmts,2);
}
