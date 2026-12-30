// The HWND callbacks run synchronously, including while Blood has mutable
// borrows. Keep SDK pointers here and queue only integer events for the model.
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <shellscalingapi.h>
#include <uxtheme.h>
#include <stdint.h>
#include <stdio.h>
#include <wchar.h>
#include <string.h>

_Static_assert(sizeof(void*)==8 && sizeof(MSG)==48 && sizeof(POINT)==8 && sizeof(RECT)==16, "Win64");
_Static_assert(sizeof(WNDCLASSEXW)==80 && sizeof(MONITORINFOEXW)==104 && sizeof(NOTIFYICONDATAW)==976, "Win64 shell");
_Static_assert(sizeof(BLENDFUNCTION)==4 && sizeof(BITMAPINFOHEADER)==40, "DIB");

enum { EVENT=WM_APP+43, TRAY=WM_APP+44, RAISE=WM_APP+45 };
static HWND controller, marker, panel;
static HANDLE guard;
static HINSTANCE instance;
static HICON icon;
static UINT taskbar;
static NOTIFYICONDATAW nid;
static HMENU menu;
static HDC dc;
static HBITMAP image;
static HGDIOBJ original;
static void *bits;
static int side;
static WCHAR folder[4096], unique[80];

static int wide(const char *s, size_t n, WCHAR *out, int cap) {
    int k = n && n < 65536 ? MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s,(int)n,out,cap-1) : 0;
    out[k]=0;
    return k;
}
static int narrow(const WCHAR *s, char *out, size_t cap) {
    return WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s,(int)wcslen(s),out,(int)cap,NULL,NULL);
}
static void post(int id, int value) { PostMessageW(controller, EVENT, id, value); }
#include "images.h"

// The marker never accepts input. This small, temporary window is the only
// drag target, including when the artwork has a hole in the middle.
static HWND grip;
static POINT grab, proposed;
static int moving, point_pending, grip_size;
static void stop_drag(void) {
    moving=0;
    if(grip && GetCapture()==grip)ReleaseCapture();
}
static LRESULT CALLBACK grip_proc(HWND h,UINT m,WPARAM w,LPARAM l) {
    POINT p={(short)LOWORD(l),(short)HIWORD(l)};
    switch(m) {
    case WM_LBUTTONDOWN:
        grab.x=p.x-grip_size/2;grab.y=p.y-grip_size/2;
        SetCapture(h); moving=GetCapture()==h;
        return 0;
    case WM_MOUSEMOVE: case WM_LBUTTONUP:
        if(moving && (m==WM_LBUTTONUP || (w&MK_LBUTTON)) && ClientToScreen(h,&p)) {
            proposed=(POINT){p.x-grab.x,p.y-grab.y};
            if(!point_pending)point_pending=PostMessageW(controller,EVENT,171,0);
        }
        if(m==WM_LBUTTONUP)stop_drag();
        return 0;
    case WM_CAPTURECHANGED: moving=0;return 0;
    case WM_CANCELMODE: stop_drag();return 0;
    case WM_LBUTTONDBLCLK: stop_drag(); post(26,0);return 0;
    case WM_KEYDOWN: if(w!=VK_ESCAPE)break;
        // fall through
    case WM_RBUTTONUP: case WM_CLOSE: stop_drag();post(172,0);return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
int cb_drag_point(POINT *p) {
    if(!point_pending)return 0;
    point_pending=0;*p=proposed;return 1;
}
static int paint_grip(int x,int y,int size) {
    HDC mem=CreateCompatibleDC(NULL);
    if(!mem)return 0;
    BITMAPINFO b={.bmiHeader={.biSize=40,.biWidth=size,.biHeight=-size,.biPlanes=1,.biBitCount=32}};
    uint32_t *pixels=NULL;
    HBITMAP buf=CreateDIBSection(mem,&b,DIB_RGB_COLORS,(void**)&pixels,NULL,0);
    BOOL ok=FALSE;
    if(buf) {
        HGDIOBJ prev=SelectObject(mem,buf);
        int t=max(2,size/24);
        for(int j=0;j<size;j++)for(int i=0;i<size;i++) {
            int a=min(i,size-1-i),b=min(j,size-1-j);
            // A nonzero alpha is required for hit testing transparent pixels.
            int r=min(a,b);
            pixels[j*size+i]=max(a,b)<size/4 && r<=t+1 ?
                (r==0 || r==t+1 ? 0xff161821 : 0xffff5768) : 0x01000000;
        }
        POINT dest={x-size/2,y-size/2},src={0};
        SIZE dim={size,size};BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        ok=UpdateLayeredWindow(grip,NULL,&dest,&dim,mem,&src,0,&blend,ULW_ALPHA);
        SelectObject(mem,prev);DeleteObject(buf);
    }
    DeleteDC(mem);
    return ok;
}
int cb_grip(int enable,int x,int y,int dpi) {
    if(!enable) {
        stop_drag();point_pending=0;
        if(grip && IsWindowVisible(grip))ShowWindow(grip,SW_HIDE);
        return 1;
    }
    if(!grip) {
        WNDCLASSEXW c={.cbSize=sizeof(c),.style=CS_DBLCLKS,.lpfnWndProc=grip_proc,
            .hInstance=instance,.hCursor=LoadCursorW(NULL,IDC_SIZEALL),.lpszClassName=L"CrossBlood.Grip"};
        if(!RegisterClassExW(&c) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return 0;
        grip=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW,c.lpszClassName,L"Move CrossBlood",
            WS_POPUP,0,0,1,1,panel,NULL,instance,NULL);
        if(!grip)return 0;
    }
    int size=2*MulDiv(24,max(96,min(480,dpi)),96);
    if(size!=grip_size && !paint_grip(x,y,size))return 0;
    grip_size=size;
    return SetWindowPos(grip,HWND_TOPMOST,x-size/2,y-size/2,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_SHOWWINDOW);
}

static LRESULT panel_message(HWND,UINT,WPARAM,LPARAM);
static void panel_cleanup(void);
static int panel_key(MSG*);
// Poll only the selected mouse button and/or pointer while the mode is on.
// Losing the foreground clears a hold until the button has been released.
static int follow_mouse,hold_button,pressed,hold_blocked,watch_timer;
static POINT mouse_pos;
static HWND hold_owner;
static int sample_mouse(void) {
    static const int vk[]={0,VK_RBUTTON,VK_MBUTTON,VK_XBUTTON1,VK_XBUTTON2};
    int was=pressed;POINT prior=mouse_pos;
    if(follow_mouse)GetCursorPos(&mouse_pos);
    if(hold_button && (GetAsyncKeyState(vk[hold_button])&0x8000)) {
        HWND fg=GetForegroundWindow();
        if(pressed && fg!=hold_owner)hold_blocked=1;
        if(!hold_blocked){pressed=1;hold_owner=fg;}else pressed=0;
    } else {pressed=0;hold_blocked=0;}
    return was!=pressed || prior.x!=mouse_pos.x || prior.y!=mouse_pos.y;
}
int cb_mouse(int follow,int hold,POINT *pos) {
    if(hold<0 || hold>4)return -1;
    if(hold!=hold_button)pressed=hold_blocked=0;
    follow_mouse=follow;hold_button=hold;
    if(follow || hold) {
        if(!watch_timer && !SetTimer(controller,4,16,NULL))return -1;
        watch_timer=1;sample_mouse();
    } else if(watch_timer) { KillTimer(controller,4);watch_timer=0; }
    *pos=mouse_pos;return pressed;
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if(h==panel && panel) return panel_message(h,m,w,l);
    if (h==marker && m==WM_NCHITTEST) return HTTRANSPARENT;
    if (h==marker && m==WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (h==controller && m==taskbar && taskbar) { post(6,0); return 0; }
    switch (m) {
    case RAISE: post(2,0); return 0;
    case WM_HOTKEY: post(3,(int)w); return 0;
    case WM_TIMER:
        if(h==controller && w==4) {
            if(watch_timer && sample_mouse())post(12,0);
        } else { KillTimer(h,w); post(4,(int)w); }
        return 0;
    case WM_DISPLAYCHANGE: case WM_SETTINGCHANGE: case WM_POWERBROADCAST:
        if(h==controller) post(5, m==WM_DISPLAYCHANGE ? (int)w : 0);
        break;
    case TRAY:
        switch (LOWORD(l)) {
        case NIN_SELECT: case NIN_KEYSELECT: post(2,0); break;
        case WM_CONTEXTMENU: post(7,0); break;
        }
        return 0;
    case WM_COMMAND: post(LOWORD(w),HIWORD(w)); return 0;
    case WM_CLOSE: post(h==panel ? 10 : 9,0); return 0;
    case WM_QUERYENDSESSION: return TRUE;
    case WM_ENDSESSION: if (w) post(8,0); return 0;
    }
    return DefWindowProcW(h,m,w,l);
}

static HWND make(const WCHAR *cls, const WCHAR *title, DWORD ex, DWORD style) {
    WNDCLASSEXW c = { .cbSize=sizeof(c), .lpfnWndProc=proc, .hInstance=instance,
        .hIcon=icon, .hCursor=LoadCursorW(NULL,IDC_ARROW), .lpszClassName=cls };
    if (!RegisterClassExW(&c) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) return NULL;
    return CreateWindowExW(ex,cls,title,style,0,0,1,1,NULL,NULL,instance,NULL);
}
HWND cb_marker(void) {
    if (marker) DestroyWindow(marker);
    return marker = make(L"CrossBlood.Marker",L"CrossBlood overlay",
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,WS_POPUP);
}
int cb_open(void) {
    if (!AreDpiAwarenessContextsEqual(GetThreadDpiAwarenessContext(),DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {
        MessageBoxW(NULL,L"Per-monitor DPI v2 is required. Check Windows compatibility settings.",L"CrossBlood",MB_ICONERROR);
        return -1;
    }
    DWORD n=GetModuleFileNameW(NULL,folder,4000);
    if (!n || n>=4000 || !wcsrchr(folder,L'\\')) return -1;
    wcscpy(wcsrchr(folder,L'\\'),L"\\data");
    uint64_t id=0;
    for (WCHAR *p=folder; *p; ++p) id=id*131+towupper(*p);
    swprintf(unique,80,L"Local\\CrossBlood.%016llx",(unsigned long long)id);
    guard=CreateMutexW(NULL,FALSE,unique);
    if (!guard) return -1;
    if (GetLastError()==ERROR_ALREADY_EXISTS) {
        for(int i=0;i<80;i++) {
            HWND h=FindWindowW(L"CrossBlood.Controller",unique);
            if(h) { DWORD pid=0; GetWindowThreadProcessId(h,&pid); AllowSetForegroundWindow(pid);
                if (PostMessageW(h,RAISE,0,0)) return 0; }
            Sleep(25);
        }
        return -1;
    }
    instance=GetModuleHandleW(NULL);
    icon=LoadIconW(instance,MAKEINTRESOURCEW(1));
    taskbar=RegisterWindowMessageW(L"TaskbarCreated");
    controller=make(L"CrossBlood.Controller",unique,WS_EX_TOOLWINDOW,WS_POPUP);
    if(!controller || !cb_marker()) return -1;
    nid=(NOTIFYICONDATAW){ .cbSize=sizeof(nid), .hWnd=controller, .uID=1,
        .uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE|NIF_SHOWTIP, .uCallbackMessage=TRAY, .hIcon=icon };
    return 1;
}
HWND cb_window(int id) { return id==0 ? controller : id==1 ? marker : panel; }
int cb_tray(int action, const char *text, size_t n) {
    if(!wide(text,n,nid.szTip,128))wcscpy(nid.szTip,L"CrossBlood");
    if(!Shell_NotifyIconW(action,&nid)) return 0;
    if(action==NIM_ADD) {
        nid.uVersion=NOTIFYICON_VERSION_4;
        if(!Shell_NotifyIconW(NIM_SETVERSION,&nid)) { Shell_NotifyIconW(NIM_DELETE,&nid); return 0; }
    }
    return 1;
}
void cb_item(int id, const char *text, size_t n) {
    if(!menu) menu=CreatePopupMenu();
    WCHAR s[256]; wide(text,n,s,256);
    AppendMenuW(menu, !n ? MF_SEPARATOR : (id ? MF_STRING : MF_GRAYED),id,s);
}
int cb_popup(void) {
    POINT p; GetCursorPos(&p); SetForegroundWindow(controller);
    int id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,controller,NULL);
    PostMessageW(controller,WM_NULL,0,0);
    DestroyMenu(menu); menu=NULL; return id;
}
int cb_event(int *value) {
    MSG msg;
    for (;;) {
        int ok=GetMessageW(&msg,NULL,0,0);
        if(ok<=0) return 8;
        if(msg.hwnd==controller && msg.message==EVENT) {
            // Coalesce only consecutive positions of this same trackbar.
            if(msg.wParam>=50 && msg.wParam<=57) {
                MSG next;
                while(PeekMessageW(&next,controller,EVENT,EVENT,PM_NOREMOVE) && next.wParam==msg.wParam) {
                    if(!PeekMessageW(&msg,controller,EVENT,EVENT,PM_REMOVE))break;
                }
            }
            *value=(int)msg.lParam;
            return (int)msg.wParam;
        }
        if(panel && IsWindowVisible(panel) && panel_key(&msg))continue;
        TranslateMessage(&msg); DispatchMessageW(&msg);
    }
}
static void release_surface(void) {
    if(original) SelectObject(dc,original);
    if(image) DeleteObject(image);
    if(dc) DeleteDC(dc);
    dc=NULL; original=NULL; image=NULL; bits=NULL; side=0;
}
static HWND copies[3];
static unsigned generation,painted[3];
static int publish_at(HWND window,int x,int y) {
    POINT pos={x,y}, src={0};
    SIZE sz={side,side};
    BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
    return UpdateLayeredWindow(window,NULL,&pos,&sz,dc,&src,0,&blend,ULW_ALPHA);
}
int cb_clone(int i,int visible,int x,int y) {
    if(i<0 || i>=3)return 0;
    HWND h=copies[i];
    if(!visible){if(h && IsWindowVisible(h))ShowWindow(h,SW_HIDE);return 1;}
    if(!h)h=copies[i]=make(L"CrossBlood.Copy",L"CrossBlood overlay copy",
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,WS_POPUP);
    if(!h || !dc)return 0;
    if(painted[i]!=generation) {
        if(!publish_at(h,x,y)){ShowWindow(h,SW_HIDE);return 0;}
        painted[i]=generation;
    }
    RECT r;
    if(IsWindowVisible(h) && GetWindowRect(h,&r) && r.left==x && r.top==y)return 1;
    return SetWindowPos(h,HWND_TOPMOST,x,y,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
}
int cb_publish(const uint8_t *pixels, size_t n, int d, int x, int y) {
    if(d<1 || d>139 || n!=(size_t)(4*d*d)) return 0;
    if(d!=side) {
        release_surface();
        BITMAPINFO b={ .bmiHeader={.biSize=40,.biWidth=d,.biHeight=-d,.biPlanes=1,.biBitCount=32,.biCompression=BI_RGB} };
        if(!(dc=CreateCompatibleDC(NULL)) || !(image=CreateDIBSection(dc,&b,DIB_RGB_COLORS,&bits,NULL,0))
           || !(original=SelectObject(dc,image))) { release_surface(); return 0; }
        side=d;
    }
    memcpy(bits,pixels,n);
    generation++;
    return publish_at(marker,x,y);
}
void cb_close(void) {
    for(int i=0;i<3;i++)if(copies[i])DestroyWindow(copies[i]);
    release_tile();
    if(grip)DestroyWindow(grip);
    Shell_NotifyIconW(NIM_DELETE,&nid);
    release_surface();
    if(panel) { DestroyWindow(panel); panel_cleanup(); }
    if(marker) DestroyWindow(marker);
    if(controller) DestroyWindow(controller);
    if(guard) CloseHandle(guard);
}

// MONITORINFOEXW and WinEvent data are valid only for the native callback.
static MONITORINFOEXW displays[32];
static UINT scales[32];
static int count;
static BOOL CALLBACK add_screen(HMONITOR m, HDC hdc, LPRECT rect, LPARAM ctx) {
    (void)hdc; (void)rect; (void)ctx;
    if(count==32) return FALSE;
    MONITORINFOEXW *p=displays+count;
    p->cbSize=sizeof(*p);
    if(GetMonitorInfoW(m,(MONITORINFO*)p) && !IsRectEmpty(&p->rcMonitor)) {
        UINT dx=96,dy=96;
        if(FAILED(GetDpiForMonitor(m,MDT_EFFECTIVE_DPI,&dx,&dy))) dx=96;
        scales[count++]=dx;
    }
    return TRUE;
}
int cb_screens(void) {
    count=0; EnumDisplayMonitors(NULL,NULL,add_screen,0); return count;
}
int cb_screen(int i, RECT *r, int *dpi, int *primary, char *out, size_t cap) {
    if(i<0 || i>=count)return 0;
    *r=displays[i].rcMonitor; *dpi=scales[i]; *primary=displays[i].dwFlags & MONITORINFOF_PRIMARY;
    DISPLAY_DEVICEW device={.cb=sizeof(device)};
    if(EnumDisplayDevicesW(displays[i].szDevice,0,&device,EDD_GET_DEVICE_INTERFACE_NAME) &&
       device.DeviceID[0] && !wcschr(device.DeviceID,L'|')) {
        int n=narrow(device.DeviceID,out,cap);
        if(n>0) return n;
    }
    return narrow(displays[i].szDevice,out,cap);
}
static HWINEVENTHOOK hooks[4];
static HWND watched;
static int pending,lost;
static void CALLBACK changed(HWINEVENTHOOK hook,DWORD event,HWND h,LONG obj,LONG child,DWORD tid,DWORD time) {
    (void)tid; (void)time;
    if(!watched || (hook!=hooks[0] && hook!=hooks[1] && hook!=hooks[2] && hook!=hooks[3])) return;
    if(event!=EVENT_SYSTEM_FOREGROUND && (h!=watched || obj!=OBJID_WINDOW || child!=0))return;
    if(event==EVENT_OBJECT_DESTROY) lost=1;
    if(!pending) { pending=1; post(11,0); }
}
int cb_watch(HWND h, DWORD pid) {
    watched=NULL; pending=lost=0;
    for(int i=0;i<4;i++){ if(hooks[i]) UnhookWinEvent(hooks[i]); hooks[i]=NULL; }
    if(!h)return 1;
    watched=h;
    hooks[0]=SetWinEventHook(EVENT_SYSTEM_FOREGROUND,EVENT_SYSTEM_FOREGROUND,NULL,changed,0,0,WINEVENT_OUTOFCONTEXT);
    hooks[1]=SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE,EVENT_OBJECT_LOCATIONCHANGE,NULL,changed,pid,0,WINEVENT_OUTOFCONTEXT);
    hooks[2]=SetWinEventHook(EVENT_OBJECT_DESTROY,EVENT_OBJECT_HIDE,NULL,changed,pid,0,WINEVENT_OUTOFCONTEXT);
    hooks[3]=SetWinEventHook(EVENT_SYSTEM_MINIMIZESTART,EVENT_SYSTEM_MINIMIZEEND,NULL,changed,pid,0,WINEVENT_OUTOFCONTEXT);
    if(hooks[0] && hooks[1] && hooks[2] && hooks[3])return 1;
    cb_watch(NULL,0); return 0;
}
int cb_lost(void) { pending=0; return lost; }
int cb_target(HWND h) {
    WCHAR cls[128];
    return GetClassName(h,cls,128) && wcscmp(cls,L"Progman") && wcscmp(cls,L"WorkerW") &&
        wcscmp(cls,L"#32768") && wcscmp(cls,L"Shell_TrayWnd") && wcscmp(cls,L"Shell_SecondaryTrayWnd");
}

static void path(WCHAR *s, const WCHAR *suffix) { wcscpy(s,folder); wcscat(s,suffix); }
int cb_folder(char *out,size_t cap) { return narrow(folder,out,cap); }
int cb_browse(void) { return (INT_PTR)ShellExecuteW(panel,L"open",folder,NULL,NULL,SW_SHOWNORMAL)>32; }
int cb_prompt(const char *text, size_t n, int mode) {
    WCHAR s[12288]; wide(text,n,s,12288);
    return MessageBoxW(panel,s,L"CrossBlood",mode|MB_ICONWARNING);
}
int cb_prepare(void) {
    if(!CreateDirectoryW(folder,NULL) && GetLastError()!=ERROR_ALREADY_EXISTS) return 0;
    WCHAR temp[4096]; swprintf(temp,4096,L"%ls\\probe-%lu.tmp",folder,GetCurrentProcessId());
    HANDLE h=CreateFileW(temp,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,NULL);
    if(h==INVALID_HANDLE_VALUE)return 0;
    CloseHandle(h); return 1;
}
// -1 missing, -2 unreadable. An empty file is invalid, not missing.
int cb_read(int backup, char *out, size_t cap) {
    WCHAR s[4096]; path(s,backup?L"\\settings.bak":L"\\settings.cb");
    HANDLE h=CreateFileW(s,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    if(h==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_FILE_NOT_FOUND ? -1 : -2;
    LARGE_INTEGER n; DWORD read=0;
    BOOL ok=GetFileSizeEx(h,&n) && n.QuadPart>=0 && (uint64_t)n.QuadPart<=cap &&
        ReadFile(h,out,(DWORD)n.QuadPart,&read,NULL) && read==n.QuadPart;
    CloseHandle(h); return ok?(int)read:-2;
}
int cb_write(const char *s, size_t n, int preserve) {
    WCHAR file[4096],backup[4096],temp[4096];
    path(file,L"\\settings.cb"); path(backup,L"\\settings.bak");
    if(preserve)swprintf(backup,4096,L"%ls\\invalid-%lu-%llu.cb",folder,GetCurrentProcessId(),GetTickCount64());
    swprintf(temp,4096,L"%ls\\write-%lu-%llu.tmp",folder,GetCurrentProcessId(),GetTickCount64());
    HANDLE h=CreateFileW(temp,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE)return 0;
    DWORD wrote=0;
    BOOL ok=n<=1048576 && WriteFile(h,s,(DWORD)n,&wrote,NULL) && wrote==n && FlushFileBuffers(h);
    if(!CloseHandle(h))ok=FALSE;
    if(ok) {
        if(GetFileAttributesW(file)==INVALID_FILE_ATTRIBUTES)
            ok=MoveFileExW(temp,file,MOVEFILE_WRITE_THROUGH);
        else ok=ReplaceFileW(file,temp,backup,0,NULL,NULL);
    }
    if(!ok)DeleteFileW(temp);
    return ok;
}

#include "controls.h"
