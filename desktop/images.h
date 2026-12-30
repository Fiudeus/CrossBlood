// Win32 file handles, shell drag-and-drop ownership and bounded frame buffers.
#include <commdlg.h>
#include "tile.h"
static WCHAR dropped[4096];
static int have_drop;
static void accept_file(HDROP h) {
    UINT len=DragQueryFileW(h,0,NULL,0);
    if(!have_drop) {
        dropped[0]=0;
        if(DragQueryFileW(h,0xffffffff,NULL,0)==1 && len>0 && len<4096)
            DragQueryFileW(h,0,dropped,4096);
        have_drop=1;post(174,1);
    }
    DragFinish(h);
}
typedef struct { TileHeader header; BYTE pixels[MAX_TILE*MAX_FRAMES]; } Tile;
static Tile *playing;
static int playing_key;
static void release_tile(void) {
    free(playing);playing=NULL;playing_key=0;
}
static void tile_path(WCHAR *file,int key) {
    swprintf(file,4096,L"%ls\\image-%d.cbi",folder,key);
}
static DWORD tile_size(const Tile *t) {
    const TileHeader *h=&t->header;
    if(h->magic!=0x31494243 || !h->side || h->side>128 || !h->preferred || h->preferred>128 ||
        h->count<1 || h->count>MAX_FRAMES)return 0;
    for(unsigned i=0;i<h->count;i++)
        if(h->count>1 && (h->ms[i]<20 || h->ms[i]>10000))return 0;
    return sizeof(*h)+4*h->side*h->side*h->count;
}
static int save_tile(Tile *tile) {
    DWORD length=tile_size(tile);
    if(!length)return -1;
    int visible=0;
    for(DWORD i=3;i<length-sizeof(TileHeader);i+=4)if(tile->pixels[i]){visible=1;break;}
    if(!visible)return -1;
    WCHAR file[4096];
    for(int retry=0;retry<256;retry++) {
        int key=1+(int)((GetTickCount64()+retry)%999999999);
        tile_path(file,key);
        HANDLE h=CreateFileW(file,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        if(h==INVALID_HANDLE_VALUE){if(GetLastError()==ERROR_FILE_EXISTS)continue;return -2;}
        DWORD written=0;
        int ok=WriteFile(h,tile,length,&written,NULL) && written==length && FlushFileBuffers(h);
        if(!CloseHandle(h))ok=0;
        if(ok)return key;
        DeleteFileW(file);return -2;
    }
    return -2;
}
int cb_import(int drop,char *name,size_t n,int *len) {
    WCHAR file[4096]={0};
    *len=0;
    if(drop) {
        if(!have_drop)return 0;
        have_drop=0;wcscpy(file,dropped);dropped[0]=0;
    } else {
        OPENFILENAMEW dialog={.lStructSize=sizeof(dialog),.hwndOwner=panel,.lpstrFile=file,.nMaxFile=4096,
            .lpstrFilter=L"Crosshair images\0*.png;*.gif;*.svg\0PNG\0*.png\0GIF\0*.gif\0SVG\0*.svg\0\0",
            .Flags=OFN_EXPLORER|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT};
        if(!GetOpenFileNameW(&dialog))return CommDlgExtendedError()?-1:0;
    }
    WCHAR *ext=wcsrchr(file,L'.');
    if(!ext)return -1;
    int format=!_wcsicmp(ext,L".png")?1:!_wcsicmp(ext,L".gif")?2:!_wcsicmp(ext,L".svg")?3:0;
    if(!format)return -1;
    HANDLE h=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE)return -1;
    LARGE_INTEGER size;DWORD read=0;BYTE *data=NULL;
    if(GetFileType(h)==FILE_TYPE_DISK && GetFileSizeEx(h,&size) && size.QuadPart>0 && size.QuadPart<=4194304)
        data=calloc(1,(size_t)size.QuadPart+1);
    int ok=data && ReadFile(h,data,size.LowPart,&read,NULL) && read==size.LowPart;
    CloseHandle(h);
    if(!ok){free(data);return -1;}
    Tile *tile=calloc(1,sizeof(*tile));
    int key=-1;
    if(tile) {
        tile->header.magic=0x31494243;
        HRESULT init=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
        if(decode_tile(data,read,format,&tile->header,tile->pixels))key=save_tile(tile);
        if(SUCCEEDED(init))CoUninitialize();
        free(tile);
    }
    free(data);
    if(key>0) {
        *ext=0;
        WCHAR *base=wcsrchr(file,L'\\');
        *len=narrow(base?base+1:file,name,n);
    }
    return key;
}
static Tile *load_tile(int key) {
    WCHAR file[4096];tile_path(file,key);
    HANDLE h=CreateFileW(file,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(h==INVALID_HANDLE_VALUE)return NULL;
    LARGE_INTEGER n;Tile *t=NULL;
    if(GetFileSizeEx(h,&n) && n.QuadPart>=(LONGLONG)sizeof(TileHeader) && n.QuadPart<=(LONGLONG)sizeof(Tile)) {
        DWORD read=0;t=malloc((size_t)n.QuadPart);
        if(!t || !ReadFile(h,t,n.LowPart,&read,NULL) || read!=n.LowPart || tile_size(t)!=read) {
            free(t);t=NULL;
        }
    }
    CloseHandle(h);return t;
}
// Frame -1 is a gallery thumbnail. Never replace the live animation with one.
int cb_frame(int key,int frame,int side,int alpha,BYTE *out,size_t cap,int *delay) {
    *delay=0;
    if(key<=0) { release_tile();return 0; }
    int thumb=frame<0;
    Tile *t=key==playing_key?playing:load_tile(key);
    if(!t)return 0;
    if(!thumb && t!=playing) { release_tile();playing=t;playing_key=key; }
    int n=t->header.side,d=side?side:(int)t->header.preferred;
    if(thumb && d>34)d=34;
    if(d<1 || d>128 || cap<4u*d*d || alpha<1 || alpha>255) {
        if(t!=playing)free(t);
        return 0;
    }
    unsigned index=thumb?0:(unsigned)frame%t->header.count;
    if(t->header.count>1)*delay=t->header.ms[index];
    const BYTE *src=t->pixels+4*index*n*n;
    if(d==n && alpha==255)memcpy(out,src,4*d*d);
    else for(int y=0;y<d;y++)for(int x=0;x<d;x++) {
        // Area average for downscaling so that thin lines survive in thumbnails.
        int x0=x*n/d,x1=max(x0+1,(x+1)*n/d),y0=y*n/d,y1=max(y0+1,(y+1)*n/d);
        int sum[4]={0},div=255*(x1-x0)*(y1-y0);
        for(int j=y0;j<y1;j++)for(int i=x0;i<x1;i++)
            for(int k=0;k<4;k++)sum[k]+=src[4*(j*n+i)+k];
        for(int k=0;k<4;k++)out[4*(y*d+x)+k]=(BYTE)((sum[k]*alpha+div/2)/div);
    }
    if(t!=playing)free(t);
    return d;
}
