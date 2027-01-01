/* Generated applications link the same dynamic operations and collector as
   run mode. Only imports computed at runtime need the parser and dispatch. */
#include "interpreter.c"

#define OP(name) static Value* app_##name(Interpreter* vm,ASTNode* n)
OP(int) { return value_new_int(n->data.int_val); }
OP(float) { return value_new_float(n->data.float_val); }
OP(text) { return value_new_string(n->data.string_val); }
OP(bool) { return value_new_bool(n->data.bool_val); }
OP(null) { return value_new_null(); }
OP(break) { vm->signal=SIG_BREAK; return value_new_null(); }
OP(continue) { vm->signal=SIG_CONTINUE; return value_new_null(); }
OP(return) {
    Value* v=eval(vm,n->data.return_val);
    vm->signal=SIG_RETURN;
    return v;
}
OP(lookup) {
    Value* v=env_get(vm->env,n->data.identifier);
    if (!v) runtime_error(n->line,"Undefined variable '%s'",n->data.identifier);
    return v;
}
OP(list) {
    Value* list=value_new_list();
    for (int i=0;i<n->data.list.count;i++) list_append(list,eval(vm,n->data.list.items[i]));
    return list;
}
OP(dict) {
    Value* dict=value_new_dict();
    for (int i=0;i<n->data.dict.count;i++) {
        Value* key=eval(vm,n->data.dict.keys[i]);
        dict_set(dict,key,eval(vm,n->data.dict.values[i]));
    }
    return dict;
}
#undef OP
