#include "melody_plugin.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
void runtime_error(int line,const char* fmt,...);

/* Keep native code resident for the process lifetime. Live handles may
   need its finalizers even after the module itself becomes unreachable. */
Value* melody_load(const char* path) {
    static const MelodyAPI api = {
        1,sizeof(Value),value_new_null,value_new_bool,value_new_int,value_new_float,
        value_new_string,value_bytes,value_new_list,value_new_dict,value_new_builtin,
        value_handle,list_append,dict_set,runtime_error
    };
    static struct {char* path; MelodyInit init;} loaded[64];
    static int count;
    for(int i=0;i<count;i++) if(!strcmp(path,loaded[i].path)) return loaded[i].init(&api);
    if(count==64) runtime_error(0,"Too many native modules");
#ifdef _WIN32
    HMODULE mod = LoadLibraryExA(path,NULL,LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!mod) runtime_error(0,"Cannot load native module %s (Windows error %lu)",path,GetLastError());
    union { FARPROC raw; MelodyInit init; } entry = {.raw=GetProcAddress(mod,"melody_plugin_v1")};
    MelodyInit init=entry.init;
#else
    void* mod=dlopen(path,RTLD_NOW|RTLD_LOCAL);
    if (!mod) runtime_error(0,"Cannot load native module: %s",dlerror());
    MelodyInit init=(MelodyInit)dlsym(mod,"melody_plugin_v1");
#endif
    if (!init) runtime_error(0,"Expected melody_plugin_v1 in %s",path);
    loaded[count].path=melody_strdup(path);
    loaded[count++].init=init;
    return init(&api);
}
