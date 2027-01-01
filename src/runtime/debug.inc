/* Line stepping happens at statement boundaries, before evaluation. */
static void debug_stop(Interpreter* vm,ASTNode* stmt) {
    if (!vm->debug || (vm->debug>0 && vm->debug!=stmt->line)) return;
    fprintf(stderr,"%s:%d:%d\n",stmt->file,stmt->line,stmt->col);
    char command[256];
    for (;;) {
        fputs("debug> ",stderr);
        if (!fgets(command,sizeof command,stdin)) { vm->debug=0; return; }
        command[strcspn(command,"\r\n")]=0;
        if (!strcmp(command,"s")) { vm->debug=-1; return; }
        if (!strcmp(command,"c")) { vm->debug=0; return; }
        if (!strncmp(command,"b ",2) && atoi(command+2)>0) { vm->debug=atoi(command+2); return; }
        if (!strncmp(command,"p ",2)) {
            Value* v=env_get(vm->env,command+2);
            if (!v) fputs("undefined\n",stderr);
            else if (v->type==VAL_DICT || v->type==VAL_LIST) fprintf(stderr,"<%s>\n",value_type_name(v));
            else { char* text=value_to_string(v); fprintf(stderr,"%s\n",text); free(text); }
        } else fputs("s step | b LINE run to line | p NAME print | c continue\n",stderr);
    }
}
