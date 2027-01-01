#include "ui_module.h"

void runtime_error(int line, const char* fmt, ...);

#if defined(_WIN32) || defined(MELODY_GTK)
static int timer_value(Value* v) {
    if (v->type!=VAL_INT || v->as.integer<0 || v->as.integer>60000)
        runtime_error(0,"ui: expected 0 to 60000 milliseconds");
    return (int)v->as.integer;
}
static int spacing_value(Value* v) {
    if (v->type != VAL_INT || v->as.integer < 0 || v->as.integer > 200)
        runtime_error(0,"ui: spacing must be 0 to 200 pixels");
    return (int)v->as.integer;
}
#if defined(_WIN32)
#include "ui_win32.inc"
#else
#include "ui_gtk.inc"
#endif

static void add(Value* mod, const char* name, BuiltinFn fn, int min_args, int max_args) {
    dict_set(mod, value_new_string(name), value_new_builtin(name, fn, min_args, max_args));
}
#endif

Value* create_ui_module(void) {
#if defined(_WIN32) || defined(MELODY_GTK)
    Value* mod = value_new_dict();
    add(mod, "window", ui_window, 1, 2);
    add(mod, "spacing", ui_spacing, 1, 1);
    add(mod, "accessible", ui_accessible, 2, 2);
    add(mod, "label", ui_label, 1, 1);
    add(mod, "input", ui_input, 1, 1);
    add(mod, "checkbox", ui_checkbox, 1, 1);
    add(mod, "checked", ui_checked, 1, 1);
    add(mod, "tick", ui_tick, 1, 1);
    add(mod, "button", ui_button, 1, 1);
    add(mod, "read", ui_read, 1, 1);
    add(mod, "set", ui_set, 2, 2);
    add(mod, "next", ui_next, 0, 0);
    add(mod, "close", ui_close, 0, 0);
    return mod;
#else
    runtime_error(0, "ui requires Windows or a GTK 3 build");
    return value_new_null();
#endif
}
