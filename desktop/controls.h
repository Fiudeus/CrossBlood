// Window-owned fonts, bitmaps, and the control table stay valid during reentrant
// WM_DRAWITEM / WM_CTLCOLOR* / WM_DPICHANGED calls. No borrowed text is retained.
enum { LABEL,BUTTON,PRIMARY,EDIT,COMBO,SLIDER,PREVIEW,CARD,SWATCH,HEADING,MUTED,TITLE,STATUS,TAB,TOGGLE };
enum { LIMIT=256, CW=476, CH=682 };
typedef struct {
    HWND h;
    int x,y,w,height,kind,page,active,color,d,hidden;
    uint8_t *pixels;
} Control;
static Control ui[LIMIT];
static HFONT fonts[5];
static HBRUSH bg,field;
static int dpi=96,page,scroll,limit,quiet,scene,zoom=8;
static int light;
static COLORREF base=RGB(17,18,24), surface=RGB(35,37,48), accent=RGB(255,87,104);
static COLORREF ink=RGB(246,246,250), muted=RGB(170,176,194), border=RGB(56,58,72);
static COLORREF selected=RGB(68,36,49), highlight=RGB(255,122,135);
static int px(int v) { return MulDiv(v,dpi,96); }
static COLORREF from_rgb(int c) { return RGB(c>>16,c>>8,c); }
static void fill(HDC h, RECT r, COLORREF c) {
    SetDCBrushColor(h,c); FillRect(h,&r,GetStockObject(DC_BRUSH));
}
static void box(HDC h,RECT r,COLORREF bgc,COLORREF line,int rad) {
    SetDCBrushColor(h,bgc); SetDCPenColor(h,line);
    SelectObject(h,GetStockObject(DC_BRUSH)); SelectObject(h,GetStockObject(DC_PEN));
    RoundRect(h,r.left,r.top,r.right,r.bottom,px(rad),px(rad));
}
static void caption(HDC h, RECT rc, LPCWSTR s, int f, COLORREF color, int align) {
    SelectObject(h,fonts[f]); SetTextColor(h,color); SetBkMode(h,TRANSPARENT);
    DrawTextW(h,s,-1,&rc,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX|align);
}
static void tile(HDC dc,Control *c, RECT r,int scale) {
    if(!c->pixels || !c->d)return;
    int d=c->d, x=(r.left+r.right-d*scale)/2, y=(r.top+r.bottom-d*scale)/2;
    int save=SaveDC(dc); IntersectClipRect(dc,r.left,r.top,r.right,r.bottom);
    for(int j=0;j<d;j++)for(int i=0;i<d;i++) {
        const uint8_t *p=c->pixels+4*(j*d+i);
        if(!p[3])continue;
        RECT cell={x+i*scale,y+j*scale,x+(i+1)*scale,y+(j+1)*scale};
        if(!RectVisible(dc,&cell))continue;
        int a=255-p[3];
        COLORREF back=a?GetPixel(dc,max(r.left,cell.left),max(r.top,cell.top)):0;
        fill(dc,cell,RGB(p[2]+(GetRValue(back)*a+127)/255,p[1]+(GetGValue(back)*a+127)/255,p[0]+(GetBValue(back)*a+127)/255));
    }
    RestoreDC(dc,save);
}
static void preview(HDC dc,Control *c,RECT r) {
    COLORREF colors[]={RGB(29,34,45),RGB(139,192,226),RGB(61,95,67),RGB(114,103,103)};
    COLORREF color=colors[scene%4];
    fill(dc,r,color);
    int step=px(scene==3?6:20);
    for(int y=0;y<r.bottom;y+=step)for(int x=0;x<r.right;x+=step) {
        if(scene==3) {
            unsigned v=(x*127u+y*211u+x*y*11u)%118;
            fill(dc,(RECT){x,y,x+step,y+step},RGB(62+v,52+v,56+v));
        } else if(!scene) {
            SetPixelV(dc,x,y,RGB(81,85,101));
        }
    }
    int mid=r.right/3;
    RECT left={0,0,mid,r.bottom}, right={mid+1,0,r.right,r.bottom};
    fill(dc,(RECT){mid,0,mid+1,r.bottom},RGB(74,77,91));
    int mag=zoom?zoom:max(1,min(8,(r.bottom-px(4))/max(1,c->d)));
    tile(dc,c,left,1); tile(dc,c,right,mag);
    RECT tag={px(8),px(6),px(49),px(24)};
    box(dc,tag,RGB(17,18,24),RGB(17,18,24),6); caption(dc,tag,L"1 : 1",2,RGB(211,216,231),DT_CENTER);
    OffsetRect(&tag,mid,0); box(dc,tag,RGB(17,18,24),RGB(17,18,24),6);
    WCHAR magnify[16]; swprintf(magnify,16,L"%d×",mag);
    caption(dc,tag,magnify,2,RGB(211,216,231),DT_CENTER);
}
static void draw(DRAWITEMSTRUCT *p) {
    if(p->CtlID>=LIMIT)return;
    Control *c=ui+p->CtlID;
    RECT r=p->rcItem;
    int w=r.right-r.left,h=r.bottom-r.top,kind=c->kind;
    if(w<=0||h<=0)return;
    HDC dc=CreateCompatibleDC(p->hDC);
    HBITMAP buf=CreateCompatibleBitmap(p->hDC,w,h);
    HGDIOBJ prev=SelectObject(dc,buf);
    RECT b={0,0,w,h};
    WCHAR text[1024]; GetWindowTextW(c->h,text,1024);
    COLORREF white=ink,dim=muted,line=border,pink=highlight;
    int focus=p->itemState&ODS_FOCUS,pressed=p->itemState&ODS_SELECTED;
    int disabled=p->itemState&ODS_DISABLED;
    fill(dc,b,base);
    if(kind==PREVIEW) preview(dc,c,b);
    else if(kind==TITLE) {
        DrawIconEx(dc,0,(h-px(30))/2,icon,px(30),px(30),0,NULL,DI_NORMAL);
        b.left+=px(38);caption(dc,b,text,3,white,DT_LEFT);
    } else if(kind==LABEL || kind==MUTED || kind==HEADING) {
        COLORREF col=c->color?(light?RGB(161,36,56):from_rgb(c->color)):kind==HEADING?pink:kind==MUTED?dim:white;
        caption(dc,b,text,kind==LABEL?0:kind==HEADING?1:2,col,DT_LEFT);
    } else if(kind==STATUS) {
        COLORREF col=c->active?(light?RGB(0,102,73):RGB(105,239,196)):pink;
        COLORREF bgc=c->active?(light?RGB(213,245,233):RGB(22,51,48)):selected;
        box(dc,b,bgc,bgc,24);caption(dc,b,text,1,col,DT_CENTER);
    } else {
        COLORREF face=kind==PRIMARY?accent:c->active?selected:kind==TAB?base:surface;
        if(pressed)face=selected;
        box(dc,b,face,c->active?accent:kind==PRIMARY?accent:kind==TAB?base:line,9);
        if(kind==TOGGLE) {
            caption(dc,b,c->active?L"✓":L"",1,pink,DT_CENTER);
        } else if(kind==SWATCH) {
            InflateRect(&b,-px(4),-px(4));box(dc,b,from_rgb(c->color),from_rgb(c->color),5);
        } else if(kind==CARD) {
            RECT pad={1,1,w-1,h-px(18)};
            if(light) {InflateRect(&pad,-px(3),-px(2)); box(dc,pad,RGB(44,49,65),RGB(44,49,65),6);}
            tile(dc,c,pad,max(1,min(3,(pad.bottom-px(4))/max(1,c->d))));
            if(c->color)caption(dc,(RECT){w-px(21),px(2),w-px(2),px(20)},L"★",1,RGB(255,215,119),DT_CENTER);
            b.top=h-px(21);b.left+=px(2);b.right-=px(2);
            caption(dc,b,text,2,c->active?pink:white,DT_CENTER);
        } else {
            COLORREF col=disabled?RGB(119,123,136):c->active?pink:kind==PRIMARY&&!pressed?base:kind==TAB?dim:white;
            caption(dc,b,text,1,col,DT_CENTER);
        }
    }
    if(focus && !(p->itemState&ODS_NOFOCUSRECT)) {
        RECT f={2,2,w-2,h-2};DrawFocusRect(dc,&f);
    }
    BitBlt(p->hDC,r.left,r.top,w,h,dc,0,0,SRCCOPY);
    SelectObject(dc,prev);DeleteObject(buf);DeleteDC(dc);
}
// Keep native trackbar input, range semantics, focus and UI Automation.
static LRESULT track(NMCUSTOMDRAW *p) {
    if(p->dwDrawStage!=CDDS_PREPAINT)return CDRF_DODEFAULT;
    HWND h=p->hdr.hwndFrom;
    RECT r,thumb;GetClientRect(h,&r);SendMessage(h,TBM_GETTHUMBRECT,0,(LPARAM)&thumb);
    int x=(thumb.left+thumb.right)/2,y=r.bottom/2;
    int pad=px(7),t=px(2),radius=px(6);
    HDC dc=p->hdc; int saved=SaveDC(dc);
    fill(dc,r,base);
    fill(dc,(RECT){pad,y-t,r.right-pad,y+t},light?RGB(203,210,224):RGB(59,63,78));
    fill(dc,(RECT){pad,y-t,x,y+t},accent);
    COLORREF col=GetFocus()==h ? ink : highlight;
    box(dc,(RECT){x-radius,y-radius,x+radius,y+radius},col,col,12);
    if(GetFocus()==h) DrawFocusRect(dc,&r);
    RestoreDC(dc,saved);return CDRF_SKIPDEFAULT;
}
static LRESULT CALLBACK combo_face(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data) {
    (void)id; (void)data;
    if(m!=WM_PAINT && m!=WM_PRINTCLIENT)return DefSubclassProc(h,m,w,l);
    PAINTSTRUCT ps;
    HDC dc=m==WM_PRINTCLIENT ? (HDC)w : BeginPaint(h,&ps);
    int saved=SaveDC(dc);
    WCHAR s[256];GetWindowText(h,s,256);
    RECT r;GetClientRect(h,&r);fill(dc,r,base);
    box(dc,r,surface,GetFocus()==h?accent:border,7);
    r.left+=px(9);r.right-=px(24);
    caption(dc,r,s,0,ink,DT_LEFT);
    r.left=r.right;r.right+=px(22);
    caption(dc,r,L"⌄",1,muted,DT_CENTER);
    RestoreDC(dc,saved);
    if(m==WM_PAINT)EndPaint(h,&ps);
    return 0;
}
static void layout(void) {
    RECT r;GetClientRect(panel,&r);
    limit=max(0,px(CH)-r.bottom);
    scroll=max(0,min(limit,scroll));
    SCROLLINFO si={sizeof(si),SIF_PAGE|SIF_RANGE|SIF_POS,0,px(CH)-1,(UINT)r.bottom,scroll,0};
    SetScrollInfo(panel,SB_VERT,&si,TRUE);
    for(int i=0;i<LIMIT;i++)if(ui[i].h) {
        Control *c=ui+i;
        int show=!c->hidden && (c->page<0||c->page==page);
        SetWindowPos(c->h,NULL,px(c->x),px(c->y)-scroll,px(c->w),px(c->height),
            SWP_NOZORDER|SWP_NOACTIVATE|(show?SWP_SHOWWINDOW:SWP_HIDEWINDOW));
    }
}
static void resize_panel(RECT *hint) {
    if(!panel)return;
    MONITORINFO m={.cbSize=sizeof(m)};
    GetMonitorInfoW(MonitorFromWindow(panel,MONITOR_DEFAULTTONEAREST),&m);
    RECT work=m.rcWork;
    dpi=GetDpiForWindow(panel);
    int sizes[]={14,13,12,23,15};
    for(int k=0;k<5;k++) {
        HFONT prior=fonts[k];
        fonts[k]=CreateFontW(-px(sizes[k]),0,0,0,k==3?750:k==1?600:400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        for(int i=0;i<LIMIT;i++)if(ui[i].h)SendMessage(ui[i].h,WM_SETFONT,(WPARAM)fonts[0],FALSE);
        if(prior)DeleteObject(prior);
    }
    RECT r={0,0,px(CW),px(CH)};
    AdjustWindowRectExForDpi(&r,WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,FALSE,0,dpi);
    int h=min(work.bottom-work.top,r.bottom-r.top),w=r.right-r.left;
    if(h<r.bottom-r.top)w+=GetSystemMetricsForDpi(SM_CXVSCROLL,dpi);
    int x=hint?hint->left:work.right-w-px(22),y=hint?hint->top:work.top+(work.bottom-work.top-h)/2;
    SetWindowPos(panel,NULL,max(work.left,min(x,work.right-w)),max(work.top,min(y,work.bottom-h)),w,h,SWP_NOZORDER|SWP_NOACTIVATE);
    layout(); InvalidateRect(panel,NULL,TRUE);
}
static void panel_cleanup(void) {
    for(int i=0;i<LIMIT;i++)free(ui[i].pixels);
    for(int k=0;k<5;k++)DeleteObject(fonts[k]);
    DeleteObject(bg);DeleteObject(field);
}
int cb_editor(void) {
    INITCOMMONCONTROLSEX init={sizeof(init),ICC_BAR_CLASSES|ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&init);
    bg=CreateSolidBrush(base);field=CreateSolidBrush(surface);
    panel=make(L"CrossBlood.Editor",L"CrossBlood",WS_EX_CONTROLPARENT,WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN|WS_VSCROLL);
    if(!panel)return 0;
    DragAcceptFiles(panel,TRUE);
    BOOL dark=TRUE;
    if(FAILED(DwmSetWindowAttribute(panel,20,&dark,sizeof(dark))))DwmSetWindowAttribute(panel,19,&dark,sizeof(dark));
    SetWindowTheme(panel,L"DarkMode_Explorer",NULL);
    resize_panel(NULL);
    return 1;
}
int cb_add(int id,int kind,int tab,int x,int y,int w,int h,const char *label,size_t n) {
    if(id<1||id>=LIMIT||ui[id].h)return 0;
    Control *c=ui+id;
    *c=(Control){.kind=kind,.page=tab,.x=x,.y=y,.w=w,.height=h};
    LPCWSTR cls=L"BUTTON"; DWORD style=WS_CHILD|WS_TABSTOP|BS_OWNERDRAW;
    if(kind==LABEL||kind==HEADING||kind==MUTED||kind==TITLE||kind==STATUS||kind==PREVIEW) {
        cls=L"STATIC";style=WS_CHILD|SS_OWNERDRAW;
    } else if(kind==EDIT) {
        cls=L"EDIT";style=WS_CHILD|WS_TABSTOP|ES_AUTOHSCROLL|WS_BORDER;
    } else if(kind==COMBO) {
        cls=L"COMBOBOX";style=WS_CHILD|WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL|CBS_HASSTRINGS;
    } else if(kind==SLIDER) {
        cls=TRACKBAR_CLASSW;style=WS_CHILD|WS_TABSTOP|TBS_HORZ|TBS_NOTICKS|TBS_TOOLTIPS;
    }
    WCHAR s[512]; wide(label,n,s,512);
    c->h=CreateWindowExW(0,cls,s,style,0,0,0,0,panel,(HMENU)(INT_PTR)id,instance,NULL);
    if(!c->h)return 0;
    if(kind==PREVIEW)SetWindowLongPtr(c->h,GWL_STYLE,style|WS_CLIPSIBLINGS);
    if(kind==COMBO||kind==EDIT||kind==SLIDER)SetWindowTheme(c->h,L"DarkMode_Explorer",NULL);
    SendMessage(c->h,WM_SETFONT,(WPARAM)fonts[0],FALSE);
    if(kind==COMBO)SetWindowSubclass(c->h,combo_face,id,0);
    if(kind==EDIT) {
        SendMessage(c->h,EM_SETLIMITTEXT,192,0);
        SendMessage(c->h,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(px(6),px(4)));
    }
    return 1;
}
void cb_theme(int bright,int choice) {
    static const COLORREF colors[][4]={
        {RGB(255,87,104),RGB(83,230,192),RGB(102,176,255),RGB(186,142,255)},
        {RGB(187,35,67),RGB(0,115,91),RGB(27,92,190),RGB(112,60,182)}
    };
    light=!!bright;
    accent=colors[light][choice&3];
    base=light?RGB(243,246,251):RGB(17,18,24);
    surface=light?RGB(255,255,255):RGB(35,37,48);
    ink=light?RGB(25,33,50):RGB(246,246,250);
    muted=light?RGB(69,83,108):RGB(170,176,194);
    border=light?RGB(188,199,217):RGB(56,58,72);
    highlight=!light && !choice?RGB(255,122,135):accent;
    selected=RGB((4*GetRValue(base)+GetRValue(accent))/5,(4*GetGValue(base)+GetGValue(accent))/5,
                 (4*GetBValue(base)+GetBValue(accent))/5);
    HBRUSH old_bg=bg,old_field=field;
    bg=CreateSolidBrush(base);field=CreateSolidBrush(surface);
    BOOL dark=!light;
    if(FAILED(DwmSetWindowAttribute(panel,20,&dark,sizeof(dark))))DwmSetWindowAttribute(panel,19,&dark,sizeof(dark));
    LPCWSTR name=light?L"Explorer":L"DarkMode_Explorer";
    SetWindowTheme(panel,name,NULL);
    for(int i=0;i<LIMIT;i++)if(ui[i].h && (ui[i].kind==EDIT||ui[i].kind==COMBO||ui[i].kind==SLIDER))
        SetWindowTheme(ui[i].h,name,NULL);
    DeleteObject(old_bg);DeleteObject(old_field);
    RedrawWindow(panel,NULL,NULL,RDW_ERASE|RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_FRAME);
}
void cb_page(int index) { page=index;layout(); }
void cb_hide(int id,int hidden) {
    Control *c=ui+id;
    if(c->hidden==hidden)return;
    c->hidden=hidden;
    if(c->page==page || c->page<0)ShowWindow(c->h,hidden?SW_HIDE:SW_SHOWNOACTIVATE);
}
void cb_fit(void) { RECT r; GetWindowRect(panel,&r); resize_panel(&r); }
void cb_text(int id,const char *label,size_t n) {
    WCHAR s[1024],prev[1024];wide(label,n,s,1024);GetWindowText(ui[id].h,prev,1024);
    if(wcscmp(s,prev)) { quiet++;SetWindowText(ui[id].h,s); quiet--;InvalidateRect(ui[id].h,NULL,FALSE); }
}
int cb_get(int id,char *out,size_t cap) { WCHAR s[1024];GetWindowText(ui[id].h,s,1024);return narrow(s,out,cap); }
void cb_state(int id,int active,int color) {
    Control *c=ui+id;
    if(c->active!=active || c->color!=color) { c->active=active;c->color=color;InvalidateRect(c->h,NULL,FALSE); }
}
void cb_picture(int id,const uint8_t *p,size_t n,int d,int bg,int mag) {
    if(!d){ui[id].d=0;InvalidateRect(ui[id].h,NULL,FALSE);return;}
    if(d<1||d>139||n!=4u*d*d)return;
    Control *c=ui+id; void *mem=realloc(c->pixels,n);if(!mem)return;
    c->pixels=mem;memcpy(mem,p,n);c->d=d;
    if(c->kind==PREVIEW){scene=bg;zoom=mag;}
    InvalidateRect(c->h,NULL,FALSE);
}
void cb_option(int id,int cmd,const char *label,size_t n) {
    WCHAR s[256];wide(label,n,s,256);
    if(cmd==-2)SendMessage(ui[id].h,CB_RESETCONTENT,0,0);
    else if(cmd==-1)SendMessage(ui[id].h,CB_ADDSTRING,0,(LPARAM)s);
    else {SendMessage(ui[id].h,CB_SETCURSEL,cmd,0); InvalidateRect(ui[id].h,NULL,FALSE);}
}
void cb_slider(int id,int lo,int hi,int pos) {
    HWND h=ui[id].h;
    SendMessage(h,TBM_SETRANGE,FALSE,MAKELPARAM(lo,hi));
    SendMessage(h,TBM_SETPOS,TRUE,pos);
}
static void reveal(HWND h) {
    if(!limit)return;
    RECT r,client;GetWindowRect(h,&r);GetClientRect(panel,&client);MapWindowPoints(NULL,panel,(POINT*)&r,2);
    if(r.top<0)scroll+=r.top-px(5);
    else if(r.bottom>client.bottom)scroll+=r.bottom-client.bottom+px(5);
    else return;
    layout();
}
static int panel_key(MSG *msg) {
    if(msg->hwnd!=panel&&!IsChild(panel,msg->hwnd))return 0;
    if(msg->message==WM_KEYDOWN) {
        int id=GetDlgCtrlID(msg->hwnd);
        int k=id>0&&id<LIMIT ? ui[id].kind : -1;
        if(k==COMBO && SendMessage(msg->hwnd,CB_GETDROPPEDSTATE,0,0))return 0;
        int vk=(int)msg->wParam;
        if(vk==VK_ESCAPE) {post(14,id);return 1;}
        if(vk==VK_RETURN) {
            if(k==EDIT)SetFocus(panel);
            else if(k==BUTTON||k==PRIMARY||k==CARD||k==TAB||k==SWATCH||k==TOGGLE)SendMessage(msg->hwnd,BM_CLICK,0,0);
            else post(10,0);
            return 1;
        }
        if(vk>=VK_LEFT && vk<=VK_DOWN && k!=COMBO && k!=SLIDER && (k!=EDIT||id==92||id==93)) {
            post(13,(vk-VK_LEFT)+(GetKeyState(VK_SHIFT)<0?4:0));return 1;
        }
    }
    if(IsDialogMessage(panel,msg)) { if(msg->message==WM_KEYDOWN)reveal(GetFocus());return 1; }
    return 0;
}
static LRESULT panel_message(HWND h,UINT m,WPARAM w,LPARAM l) {
    switch(m) {
    case WM_DROPFILES: accept_file((HDROP)w);return 0;
    case WM_SIZE: if(w==SIZE_MINIMIZED)post(172,0);break;
    case WM_NOTIFY: {
        NMHDR *p=(NMHDR*)l;
        if(p && p->code==NM_CUSTOMDRAW && p->idFrom<LIMIT && ui[p->idFrom].kind==SLIDER)return track((NMCUSTOMDRAW*)l);
        break;
    }
    case WM_ERASEBKGND: { RECT r; GetClientRect(h,&r); FillRect((HDC)w,&r,bg);return 1; }
    case WM_DRAWITEM: if(l)draw((DRAWITEMSTRUCT*)l);return TRUE;
    case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)w,ink);SetBkColor((HDC)w,m==WM_CTLCOLORSTATIC?base:surface);
        return (LRESULT)(m==WM_CTLCOLORSTATIC?bg:field);
    case WM_MOUSEWHEEL: if(limit) {scroll-=GET_WHEEL_DELTA_WPARAM(w)*px(45)/120;layout();}return 0;
    case WM_VSCROLL:
        switch(LOWORD(w)) {
        case SB_THUMBTRACK: scroll=HIWORD(w);break;
        case SB_LINEUP: scroll-=px(24);break; case SB_LINEDOWN: scroll+=px(24);break;
        case SB_PAGEUP:scroll-=px(160);break;case SB_PAGEDOWN:scroll+=px(160);break;
        }
        layout(); return 0;
    case WM_DPICHANGED: resize_panel((RECT*)l);return 0;
    case WM_HSCROLL:
        if(l)post(GetDlgCtrlID((HWND)l),(int)SendMessage((HWND)l,TBM_GETPOS,0,0));
        return 0;
    case WM_COMMAND: {
        int id=LOWORD(w),code=HIWORD(w);
        if(quiet||!id||id>=LIMIT)return 0;
        int kind=ui[id].kind;
        if(kind==COMBO && code==CBN_SELCHANGE)post(id,(int)SendMessage(ui[id].h,CB_GETCURSEL,0,0));
        else if(kind==EDIT && code==(id==175 ? EN_CHANGE : EN_KILLFOCUS))post(id,0);
        else if(kind!=EDIT && kind!=COMBO && code==BN_CLICKED)post(id,0);
        return 0;
    }
    case WM_CLOSE: SetFocus(h);post(10,0);return 0;
    }
    return DefWindowProc(h,m,w,l);
}

int cb_copy(const char *text, size_t n) {
    WCHAR s[256]; int len=wide(text,n,s,256);
    if(!len || !OpenClipboard(panel))return 0;
    HGLOBAL obj=GlobalAlloc(GMEM_MOVEABLE,2*(len+1)); int ok=0;
    if(obj) {
        void *ptr=GlobalLock(obj);
        if(ptr) {
            memcpy(ptr,s,2*(len+1));GlobalUnlock(obj);
            if(EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,obj))ok=1;
        }
        if(!ok)GlobalFree(obj);
    }
    CloseClipboard();return ok;
}
void cb_select(int id) { SetFocus(ui[id].h);SendMessage(ui[id].h,EM_SETSEL,0,-1); }
