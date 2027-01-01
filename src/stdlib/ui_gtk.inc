/* GTK 3. Keep the platform types private to this backend. */
#include <stdint.h>
#ifdef MELODY_GTK_RUNTIME
/* For distributions with only the GTK runtime installed. */
extern int gtk_init_check(int*,char***), gtk_main_iteration_do(int);
extern void *gtk_window_new(int), *gtk_box_new(int,int), *gtk_label_new(const char*);
extern unsigned g_timeout_add(unsigned,int(*)(void*),void*);
extern int g_source_remove(unsigned),gtk_toggle_button_get_active(void*);
extern void* gtk_check_button_new_with_label(const char*);
extern void *gtk_button_new_with_label(const char*), *gtk_text_view_new(void);
extern void *gtk_text_view_get_buffer(void*), *gtk_widget_get_accessible(void*);
extern void gtk_window_set_title(void*,const char*), gtk_container_add(void*,void*);
extern void gtk_container_set_border_width(void*,unsigned), gtk_box_set_spacing(void*,int);
extern void gtk_box_pack_start(void*,void*,int,int,unsigned), gtk_text_view_set_wrap_mode(void*,int);
extern void gtk_widget_set_size_request(void*,int,int), gtk_widget_show_all(void*), gtk_widget_destroy(void*);
extern void gtk_text_buffer_set_text(void*,const char*,int), gtk_label_set_text(void*,const char*);
extern void gtk_button_set_label(void*,const char*), atk_object_set_name(void*,const char*);
extern void g_object_get(void*,const char*,...), g_free(void*);
extern unsigned long g_signal_connect_data(void*,const char*,void(*)(void),void*,void*,int);
#define G_CALLBACK(f) ((void(*)(void))(f))
#else
#include <gtk/gtk.h>
#endif

enum {LABEL, INPUT, BUTTON, CHECKBOX};
static unsigned timer;
static int ticks;
static int timer_event(void* data) { ticks=1; return 1; }
static void *window, *box;
static struct { void* widget; int kind; } controls[1024];
static int count, clicked, visible;

static const char* text(Value* v) {
    if (v->type != VAL_STRING) runtime_error(0, "ui: expected text");
    return v->as.string;
}
static int control(Value* id) {
    if (!window || id->type != VAL_INT || id->as.integer < 1 || id->as.integer > count)
        runtime_error(0, "ui: invalid control id");
    return (int)id->as.integer;
}
static void destroy(void* widget, void* data) { if (timer) g_source_remove(timer);
    timer=0; window = NULL; count = clicked = ticks = 0; }
static void click(void* widget, void* data) { clicked = (int)(intptr_t)data; }

static Value* ui_window(Value** a,int n) {
    if (window) runtime_error(0,"ui: close the current window first");
    if (n==2 && a[1]->type!=VAL_BOOL) runtime_error(0,"ui: expected boolean visibility");
    const char* title = text(a[0]);
    if (!gtk_init_check(NULL,NULL)) runtime_error(0,"ui: no display available");
    window = gtk_window_new(0);
    gtk_window_set_title(window,title);
    gtk_container_set_border_width(window,20);
    box = gtk_box_new(1,12);
    gtk_container_add(window,box);
    g_signal_connect_data(window,"destroy",G_CALLBACK(destroy),NULL,NULL,0);
    visible = n==1 || a[1]->as.boolean;
    if (visible) gtk_widget_show_all(window);
    return value_new_null();
}
static Value* ui_spacing(Value** a,int n) {
    if (!window) runtime_error(0,"ui: open a window first");
    gtk_box_set_spacing(box,spacing_value(a[0]));
    return value_new_null();
}
static Value* append_widget(int kind,Value* label) {
    if (!window || count>=1023) runtime_error(0,"ui: cannot add control");
    const char* s = text(label);
    int id = ++count;
    void* w;
    if (kind == INPUT) {
        w = gtk_text_view_new();
        gtk_text_view_set_wrap_mode(w,3);
        gtk_text_buffer_set_text(gtk_text_view_get_buffer(w),s,-1);
    } else if (kind == BUTTON || kind == CHECKBOX) {
        w = kind == CHECKBOX ? gtk_check_button_new_with_label(s) : gtk_button_new_with_label(s);
        g_signal_connect_data(w,"clicked",G_CALLBACK(click),(void*)(intptr_t)id,NULL,0);
    } else w = gtk_label_new(s);
    controls[id].widget = w;
    controls[id].kind = kind;
    gtk_widget_set_size_request(w,480,kind == INPUT ? 150 : 40);
    gtk_box_pack_start(box,w,kind == INPUT,1,0);
    if (visible) gtk_widget_show_all(window);
    return value_new_int(id);
}
static Value* ui_label(Value** a,int n) { return append_widget(LABEL,a[0]); }
static Value* ui_input(Value** a,int n) { return append_widget(INPUT,a[0]); }
static Value* ui_button(Value** a,int n) { return append_widget(BUTTON,a[0]); }
static Value* ui_read(Value** a,int n) {
    int id = control(a[0]);
    void* w = controls[id].widget;
    char* s = NULL;
    if (controls[id].kind == INPUT) g_object_get(gtk_text_view_get_buffer(w),"text",&s,NULL);
    else g_object_get(w,"label",&s,NULL);
    Value* result = value_new_string(s ? s : "");
    g_free(s);
    return result;
}
static Value* ui_set(Value** a,int n) {
    int id = control(a[0]);
    void* w = controls[id].widget;
    const char* s = text(a[1]);
    if (controls[id].kind == INPUT) gtk_text_buffer_set_text(gtk_text_view_get_buffer(w),s,-1);
    else if (controls[id].kind != LABEL) gtk_button_set_label(w,s);
    else gtk_label_set_text(w,s);
    return value_new_null();
}
static Value* ui_accessible(Value** a,int n) {
    atk_object_set_name(gtk_widget_get_accessible(controls[control(a[0])].widget),text(a[1]));
    return value_new_null();
}
static Value* ui_checkbox(Value** a,int n) { return append_widget(CHECKBOX,a[0]); }
static Value* ui_checked(Value** a,int n) {
    int id=control(a[0]);
    if (controls[id].kind!=CHECKBOX) runtime_error(0,"ui: expected checkbox");
    return value_new_bool(gtk_toggle_button_get_active(controls[id].widget));
}
static Value* ui_tick(Value** a,int n) {
    if (!window) runtime_error(0,"ui: open a window first");
    int ms=timer_value(a[0]);
    if (timer) g_source_remove(timer);
    ticks=0;
    timer=ms ? g_timeout_add(ms,timer_event,NULL) : 0;
    return value_new_null();
}
static Value* ui_next(Value** a,int n) {
    while (window && !clicked && !ticks) gtk_main_iteration_do(1);
    if (window && ticks && !clicked) { ticks=0; return value_new_int(0); }
    int id = clicked;
    clicked = 0;
    return window && id ? value_new_int(id) : value_new_null();
}
static Value* ui_close(Value** a,int n) {
    if (window) gtk_widget_destroy(window);
    return value_new_null();
}
