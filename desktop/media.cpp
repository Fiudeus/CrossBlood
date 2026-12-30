// Win32 codec adapter only. The Windows SDK exposes ID2D1DeviceContext5 as
// a C++ interface. No C++ state crosses the ABI or survives an import.
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#define NTDDI_VERSION 0x0A000005
#include <windows.h>
#include <objidl.h>
#include <shlwapi.h>
#include <gdiplus.h>
#include <d3d11.h>
#include <d2d1_3.h>
#include <stdint.h>
#include <math.h>
#include "tile.h"

template<class T> struct Ref {
    T *ptr=nullptr;
    ~Ref() { if(ptr)ptr->Release(); }
    T *operator->() const { return ptr; }
    T **out() { return &ptr; }
};

static bool vector_tile(IStream *stream, TileHeader *header, BYTE *pixels) {
    // Software device avoids dependence on an application's graphics device.
    Ref<ID3D11Device> d3;
    Ref<IDXGIDevice> dxgi;
    Ref<ID2D1Factory1> factory;
    Ref<ID2D1Device> d2;
    Ref<ID2D1DeviceContext> base;
    Ref<ID2D1DeviceContext5> ctx;
    Ref<ID2D1SvgDocument> doc;
    Ref<ID2D1SvgElement> root;
    Ref<ID2D1Bitmap1> canvas,read;
    if(FAILED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        nullptr,0,D3D11_SDK_VERSION,d3.out(),nullptr,nullptr)) ||
        FAILED(d3->QueryInterface(IID_PPV_ARGS(dxgi.out()))) ||
        FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.out())) ||
        FAILED(factory->CreateDevice(dxgi.ptr,d2.out())) ||
        FAILED(d2->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE,base.out())) ||
        FAILED(base->QueryInterface(IID_PPV_ARGS(ctx.out()))) ||
        FAILED(ctx->CreateSvgDocument(stream,{128,128},doc.out())))return false;
    doc->GetRoot(root.out());
    if(!root.ptr)return false;
    FLOAT w=128,h=128;
    D2D1_SVG_LENGTH len;
    if(SUCCEEDED(root->GetAttributeValue(L"width",&len)) && len.units==D2D1_SVG_LENGTH_UNITS_NUMBER)w=len.value;
    if(SUCCEEDED(root->GetAttributeValue(L"height",&len)) && len.units==D2D1_SVG_LENGTH_UNITS_NUMBER)h=len.value;
    if(!(w>0 && w<=8192 && h>0 && h<=8192))return false;
    float span=w>h?w:h,scale=128/span;
    if(FAILED(doc->SetViewportSize({w,h})))return false;
    D2D1_BITMAP_PROPERTIES1 props={};
    props.pixelFormat={DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED};
    props.dpiX=props.dpiY=96;
    props.bitmapOptions=D2D1_BITMAP_OPTIONS_TARGET;
    if(FAILED(ctx->CreateBitmap({128,128},nullptr,0,&props,canvas.out())))return false;
    props.bitmapOptions=D2D1_BITMAP_OPTIONS_CPU_READ|D2D1_BITMAP_OPTIONS_CANNOT_DRAW;
    if(FAILED(ctx->CreateBitmap({128,128},nullptr,0,&props,read.out())))return false;
    ctx->SetTarget(canvas.ptr);
    ctx->BeginDraw();ctx->Clear(nullptr);
    D2D1_MATRIX_3X2_F matrix=D2D1::Matrix3x2F(scale,0,0,scale,(128-w*scale)/2,(128-h*scale)/2);
    ctx->SetTransform(&matrix);ctx->DrawSvgDocument(doc.ptr);
    if(FAILED(ctx->EndDraw()))return false;
    ctx->SetTarget(nullptr);
    D2D1_MAPPED_RECT map;
    if(FAILED(read->CopyFromBitmap(nullptr,canvas.ptr,nullptr)) || FAILED(read->Map(D2D1_MAP_OPTIONS_READ,&map)))return false;
    for(int y=0;y<128;y++)memcpy(pixels+512*y,map.bits+map.pitch*y,512);
    read->Unmap();
    header->side=128;
    header->preferred=span<1?1:span>128?128:(unsigned)ceilf(span);
    header->count=1;
    return true;
}

static bool bitmap_tiles(IStream *stream,bool gif,TileHeader *header,BYTE *pixels) {
    using namespace Gdiplus;
    Bitmap source(stream,FALSE);
    if(source.GetLastStatus()!=Ok)return false;
    GUID format;
    if(source.GetRawFormat(&format)!=Ok || format!=(gif?ImageFormatGIF:ImageFormatPNG))return false;
    UINT w=source.GetWidth(),h=source.GetHeight();
    UINT frames=gif?source.GetFrameCount(&FrameDimensionTime):1;
    if(!w || !h || w>2048 || h>2048 || !frames || frames>MAX_FRAMES || w*h*frames>32000000)return false;
    UINT span=w>h?w:h,d=span>128?128:span;
    int dw=MulDiv(w,d,span),dh=MulDiv(h,d,span);
    if(!dw||!dh)return false;
    header->side=header->preferred=d;header->count=frames;
    if(frames>1) {
        alignas(PropertyItem) BYTE buffer[sizeof(PropertyItem)+MAX_FRAMES*sizeof(UINT)]={};
        auto item=(PropertyItem*)buffer;
        UINT size=source.GetPropertyItemSize(PropertyTagFrameDelay);
        bool timed=size>=sizeof(PropertyItem) && size<=sizeof(buffer) &&
            source.GetPropertyItem(PropertyTagFrameDelay,size,item)==Ok && item->type==PropertyTagTypeLong &&
            item->length>=frames*sizeof(UINT) && item->value;
        for(UINT i=0;i<frames;i++) {
            UINT delay=timed?((UINT*)item->value)[i]:10;
            header->ms[i]=delay==0?100:delay<2?20:delay>1000?10000:delay*10;
        }
    }
    for(UINT f=0;f<frames;f++) {
        if(frames>1 && source.SelectActiveFrame(&FrameDimensionTime,f)!=Ok)return false;
        Bitmap frame(d,d,4*d,PixelFormat32bppPARGB,pixels+f*4*d*d);
        Graphics g(&frame);
        if(g.Clear(0)!=Ok)return false;
        if(span>d)g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        if(g.DrawImage(&source,(int)(d-dw)/2,(int)(d-dh)/2,dw,dh)!=Ok)return false;
    }
    return true;
}

extern "C" int decode_tile(BYTE *bytes,DWORD size,int format,TileHeader *header,BYTE *pixels) {
    // Only local, self-contained graphics. Never resolve a reference or script.
    if(format==3) {
        if(size>524288 || memchr(bytes,0,size) || !strstr((char*)bytes,"<svg"))return 0;
        const char *deny[]={"<!DOCTYPE","<!ENTITY","<script","<image","<foreignObject","href=","url(","<use","<?xml-stylesheet"};
        for(auto s:deny)if(StrStrIA((char*)bytes,s))return 0;
    } else if(format==1) {
        if(size<24 || memcmp(bytes,"\x89PNG\r\n\x1a\n",8) || memcmp(bytes+12,"IHDR",4))return 0;
        for(int p=16;p<=20;p+=4)if(bytes[p]||bytes[p+1]||256*bytes[p+2]+bytes[p+3]>2048)return 0;
    } else if(format!=2 || size<13 || memcmp(bytes,"GIF8",4) ||
              bytes[6]+256*bytes[7]>2048 || bytes[8]+256*bytes[9]>2048)return 0;
    Ref<IStream> stream;
    stream.ptr=SHCreateMemStream(bytes,size);
    if(!stream.ptr)return 0;
    if(format==3)return vector_tile(stream.ptr,header,pixels);
    Gdiplus::GdiplusStartupInput input;
    input.SuppressExternalCodecs=TRUE;
    ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok)return 0;
    bool ok=bitmap_tiles(stream.ptr,format==2,header,pixels);
    Gdiplus::GdiplusShutdown(token);
    return ok;
}
