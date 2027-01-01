#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <oleacc.h>
static int spacing, ticks;
static IAccPropServices* accessibility;
static int initialized_com;


/* Single-window, single-threaded event loop. No Melody code runs inside
   a Win32 callback, so exceptions cannot unwind through the OS. */
static HWND window;
static HFONT font;
static int y, next_id, clicked;

static LRESULT CALLBACK handle_message(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_TIMER && w == 1) { ticks=1; return 0; }
    if (msg == WM_COMMAND && HIWORD(w) == BN_CLICKED) {
        clicked = LOWORD(w);
        return 0;
    }
    if (msg == WM_DESTROY) {
        if (accessibility) {
            MSAAPROPID prop = PROPID_ACC_NAME;
            for (int i = 100; i < next_id; i++)
                IAccPropServices_ClearHwndProps(accessibility,GetDlgItem(hwnd,i),OBJID_CLIENT,CHILDID_SELF,&prop,1);
            IAccPropServices_Release(accessibility);
            accessibility = NULL;
        }
        if (initialized_com) CoUninitialize();
        initialized_com = 0;
        window = NULL;
        DeleteObject(font);
        font = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, w, l);
}

static wchar_t* wide(Value* value) {
    if (value->type != VAL_STRING) runtime_error(0, "ui: expected text");
    const char* s = value->as.string;
    int len = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, NULL, 0);
    if (!len) runtime_error(0, "ui: invalid UTF-8");
    wchar_t* buf = malloc(len * sizeof(*buf));
    if (!buf) runtime_error(0, "ui: out of memory");
    MultiByteToWideChar(CP_UTF8, 0, s, -1, buf, len);
    return buf;
}

static Value* ui_window(Value** args, int argc) {
    if (window) runtime_error(0, "ui.window(): close the current window first");
    if (argc == 2 && args[1]->type != VAL_BOOL) runtime_error(0, "ui: expected boolean visibility");
    HINSTANCE instance = GetModuleHandleW(NULL);
    WNDCLASSW wc = {0};
    wc.hInstance = instance;
    wc.lpszClassName = L"MelodyWindow";
    wc.lpfnWndProc = handle_message;
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        runtime_error(0, "ui: cannot register window class");
    wchar_t* title = wide(args[0]);
    window = CreateWindowExW(0, wc.lpszClassName, title,
        WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 540, 120, NULL, NULL, instance, NULL);
    free(title);
    if (!window) runtime_error(0, "ui: cannot create window");
    font = CreateFontW(-18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    ticks = 0;
    spacing = 12;
    y = 20;
    next_id = 100;
    clicked = 0;
    if (argc == 1 || args[1]->as.boolean) ShowWindow(window, SW_SHOW);
    return value_new_null();
}

static void require_window(void) {
    if (!window) runtime_error(0, "ui: open a window first");
}

static Value* add_control(Value* value, const wchar_t* cls, DWORD style, int height) {
    require_window();
    if (next_id >= 65535) runtime_error(0, "ui: too many controls");
    wchar_t* text = wide(value);
    int id = next_id++;
    HWND child = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, 20, y,
        480, height, window, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    free(text);
    if (!child) runtime_error(0, "ui: cannot create control");
    SendMessageW(child, WM_SETFONT, (WPARAM)font, TRUE);
    y += height + spacing;
    SetWindowPos(window, NULL, 0, 0, 540, y + 58, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    return value_new_int(id);
}

static Value* ui_label(Value** args, int argc) {
    return add_control(args[0], L"STATIC", SS_LEFT | SS_NOPREFIX, 44);
}

static Value* ui_input(Value** args, int argc) {
    return add_control(args[0], L"EDIT", WS_TABSTOP | WS_BORDER | ES_MULTILINE |
                       ES_WANTRETURN | ES_AUTOVSCROLL | WS_VSCROLL, 150);
}

static Value* ui_button(Value** args, int argc) {
    return add_control(args[0], L"BUTTON", WS_TABSTOP | BS_PUSHBUTTON, 40);
}

static HWND control(Value* id) {
    require_window();
    if (id->type != VAL_INT || id->as.integer < 100 || id->as.integer >= next_id)
        runtime_error(0, "ui: invalid control id");
    return GetDlgItem(window, (int)id->as.integer);
}

static Value* ui_read(Value** args, int argc) {
    HWND child = control(args[0]);
    int len = GetWindowTextLengthW(child);
    wchar_t* buf = calloc(len + 1, sizeof(*buf));
    if (!buf) runtime_error(0, "ui: out of memory");
    GetWindowTextW(child, buf, len + 1);
    int size = WideCharToMultiByte(CP_UTF8, 0, buf, -1, NULL, 0, NULL, NULL);
    char* result = malloc(size);
    if (!result || !size) {
        free(buf);
        free(result);
        runtime_error(0, "ui: cannot read text");
    }
    WideCharToMultiByte(CP_UTF8, 0, buf, -1, result, size, NULL, NULL);
    free(buf);
    return value_new_string_take(result);
}

static Value* ui_set(Value** args, int argc) {
    HWND child = control(args[0]);
    wchar_t* text = wide(args[1]);
    BOOL ok = SetWindowTextW(child, text);
    free(text);
    if (!ok) runtime_error(0, "ui: cannot set text");
    return value_new_null();
}

static Value* ui_checkbox(Value** args,int argc) {
    return add_control(args[0],L"BUTTON",WS_TABSTOP | BS_AUTOCHECKBOX,32);
}
static Value* ui_checked(Value** args,int argc) {
    HWND child=control(args[0]);
    if ((GetWindowLongW(child,GWL_STYLE)&BS_TYPEMASK)!=BS_AUTOCHECKBOX)
        runtime_error(0,"ui: expected checkbox");
    return value_new_bool(SendMessageW(child,BM_GETCHECK,0,0)==BST_CHECKED);
}
static Value* ui_tick(Value** args,int argc) {
    require_window();
    int ms=timer_value(args[0]);
    KillTimer(window,1);
    ticks=0;
    if (ms && !SetTimer(window,1,ms,NULL)) runtime_error(0,"ui: timer failed");
    return value_new_null();
}

static Value* ui_next(Value** args, int argc) {
    MSG msg;
    while (window && !clicked && !ticks) {
        int result = GetMessageW(&msg, NULL, 0, 0);
        if (result < 0) runtime_error(0, "ui: message loop failed");
        if (!result) break;
        if (!IsDialogMessageW(window, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (window && ticks && !clicked) { ticks=0; return value_new_int(0); }
    int id = clicked;
    clicked = 0;
    return window && id ? value_new_int(id) : value_new_null();
}

static Value* ui_close(Value** args, int argc) {
    if (window) DestroyWindow(window);
    return value_new_null();
}

static Value* ui_spacing(Value** args,int argc) {
    require_window();
    spacing = spacing_value(args[0]);
    return value_new_null();
}

static Value* ui_accessible(Value** args,int argc) {
    HWND child = control(args[0]);
    if (!accessibility) {
        if (!initialized_com) initialized_com = SUCCEEDED(CoInitialize(NULL));
        HRESULT hr = CoCreateInstance(&CLSID_AccPropServices,NULL,CLSCTX_INPROC_SERVER,
                                      &IID_IAccPropServices,(void**)&accessibility);
        if (FAILED(hr)) runtime_error(0,"ui: accessibility services unavailable");
    }
    wchar_t* name = wide(args[1]);
    HRESULT hr = IAccPropServices_SetHwndPropStr(accessibility,child,OBJID_CLIENT,CHILDID_SELF,PROPID_ACC_NAME,name);
    free(name);
    if (FAILED(hr)) runtime_error(0,"ui: cannot set accessible name");
    return value_new_null();
}
