/* MCBlood - DirectX 10 1:1 Minecraft 26.4.1 Title/Menu UI
 * language: C, file: native/dx10_client.c, target: Windows 10/11 (MSVC/clang)
 * Runtime assets: %APPDATA%\Migurinth\meta\versions\26.4.1\26.4.1.jar
 *                 %APPDATA%\Migurinth\meta\assets\indexes\36.json + objects/ (sounds)
 * Fallback: %APPDATA%\.minecraft\...
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static uint64_t g_time_ms_stub = 0;

#ifdef _WIN32
#define _CRT_SECURE_NO_WARNINGS
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <shlobj.h>
#include <d3d10.h>
#include <dxgi.h>
#include <d3dcompiler.h>
#include <wincodec.h>

#ifdef _MSC_VER
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "d3d10.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "uuid.lib")
#pragma comment(lib, "dxguid.lib")
#pragma comment(lib, "oleaut32.lib")
#endif

#define WND_W_DEF 854
#define WND_H_DEF 480
#define MAX_BTNS 64
#define MAX_SLIDERS 32
#define MAX_TOGGLES 32
#define MAX_LABELS 48
#define MAX_TEXTINPUTS 8
#define MAX_LISTITEMS 64

static HWND g_hwnd = NULL;
static int g_should_close = 0;
static int g_width = WND_W_DEF;
static int g_height = WND_H_DEF;
static int g_gui_scale = 2;
static int g_gui_w = WND_W_DEF / 2;
static int g_gui_h = WND_H_DEF / 2;

static int calc_gui_scale(int w, int h) {
    (void)w; (void)h;
    return 1;
}
static void update_gui_scale(void) {
    /* 1:1 window coords for now - stable and visible */
    g_gui_scale = 1;
    g_gui_w = g_width;
    g_gui_h = g_height;
    if (g_gui_w < 1) g_gui_w = 1;
    if (g_gui_h < 1) g_gui_h = 1;
}
static int g_mouse_x = 0;
static int g_mouse_y = 0;
static int gui_mouse_x(void) { return g_mouse_x / (g_gui_scale > 0 ? g_gui_scale : 1); }
static int gui_mouse_y(void) { return g_mouse_y / (g_gui_scale > 0 ? g_gui_scale : 1); }
static int g_mouse_down = 0;
static int g_mouse_clicked = 0;
static int g_keys[256];
static char g_char_buf[32];
static int g_char_count = 0;
static int g_backspace = 0;
static int g_mouse_captured = 0;
static LARGE_INTEGER g_qpc_freq;
static LARGE_INTEGER g_qpc_start;
static int g_qpc_inited = 0;

static uint64_t mb_time_ms_impl(void) {
    if (!g_qpc_inited) {
        QueryPerformanceFrequency(&g_qpc_freq);
        QueryPerformanceCounter(&g_qpc_start);
        g_qpc_inited = 1;
    }
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (uint64_t)((now.QuadPart - g_qpc_start.QuadPart) * 1000ULL / (uint64_t)g_qpc_freq.QuadPart);
}
static void mb_sleep_ms_impl(int ms) { if (ms > 0) Sleep((DWORD)ms); }

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CLOSE: g_should_close = 1; DestroyWindow(hwnd); return 0;
    case WM_DESTROY: g_should_close = 1; PostQuitMessage(0); return 0;
    case WM_SIZE:
        g_width = (int)(LOWORD(lp)); g_height = (int)(HIWORD(lp));
        if (g_width < 1) g_width = 1; if (g_height < 1) g_height = 1;
        update_gui_scale();
        return 0;
    case WM_MOUSEMOVE: {
        int nx = (int)(short)LOWORD(lp);
        int ny = (int)(short)HIWORD(lp);
        /* delta accumulation for game mode (center-lock uses SetCursorPos so skip those) */
        static int last_mx = -1, last_my = -1;
        if(last_mx >= 0 && g_mouse_captured){
            /* when captured we use GetCursorPos/SetCursorPos; ignore WM delta to avoid double */
        }
        last_mx = nx; last_my = ny;
        g_mouse_x = nx; g_mouse_y = ny;
        return 0;
    }
    case WM_LBUTTONDOWN:
        g_mouse_down = 1; g_mouse_clicked = 1;
        g_mouse_x = (int)(short)LOWORD(lp); g_mouse_y = (int)(short)HIWORD(lp);
        SetCapture(hwnd); return 0;
    case WM_LBUTTONUP:
        g_mouse_down = 0;
        g_mouse_x = (int)(short)LOWORD(lp); g_mouse_y = (int)(short)HIWORD(lp);
        ReleaseCapture(); return 0;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (wp < 256) g_keys[(int)wp] = 1;
        if (wp == VK_BACK) g_backspace = 1;
        return 0;
    case WM_KEYUP:
    case WM_SYSKEYUP:
        if (wp < 256) g_keys[(int)wp] = 0; return 0;
    case WM_CHAR:
        if (wp >= 32 && wp < 127 && g_char_count < 31) { g_char_buf[g_char_count++] = (char)wp; g_char_buf[g_char_count] = 0; }
        return 0;
    default: return DefWindowProcA(hwnd, msg, wp, lp);
    }
}

/* ---------- DX10 state ---------- */
static ID3D10Device *g_dev = NULL;
static IDXGISwapChain *g_swap = NULL;
static ID3D10RenderTargetView *g_rtv = NULL;
static ID3D10Texture2D *g_depth = NULL;
static ID3D10DepthStencilView *g_dsv = NULL;
static ID3D10BlendState *g_blend = NULL;
static ID3D10SamplerState *g_sampler_point = NULL;
static ID3D10SamplerState *g_sampler_linear = NULL;
static ID3D10RasterizerState *g_rast = NULL;
static ID3D10DepthStencilState *g_ds_off = NULL;
static ID3D10DepthStencilState *g_ds_on = NULL;

static ID3D10VertexShader *g_vs_2d = NULL;
static ID3D10PixelShader *g_ps_2d = NULL;
static ID3D10InputLayout *g_il_2d = NULL;
static ID3D10Buffer *g_vb_2d = NULL;
static ID3D10Buffer *g_cb_2d = NULL;

static ID3D10VertexShader *g_vs_cube = NULL;
static ID3D10PixelShader *g_ps_cube = NULL;
static ID3D10InputLayout *g_il_cube = NULL;
static ID3D10Buffer *g_vb_cube = NULL;
static ID3D10Buffer *g_cb_cube = NULL;

typedef struct { float x,y,z; float u,v; float r,g,b,a; } Vtx;
typedef struct { float ortho[16]; } CB2D;
typedef struct { float mvp[16]; float tint[4]; } CBCube;

static void mat_identity(float *m){ memset(m,0,sizeof(float)*16); m[0]=m[5]=m[10]=m[15]=1.0f; }
static void mat_ortho(float *m, float w, float h){
    memset(m,0,sizeof(float)*16);
    m[0]=2.0f/w; m[5]=-2.0f/h; m[10]=1.0f; m[15]=1.0f;
    m[12]=-1.0f; m[13]=1.0f;
}
static void mat_mul(float *o, const float *a, const float *b){
    float r[16]; int c,rw,k;
    for(c=0;c<4;c++) for(rw=0;rw<4;rw++){ r[c*4+rw]=0; for(k=0;k<4;k++) r[c*4+rw]+=a[k*4+rw]*b[c*4+k]; }
    memcpy(o,r,sizeof(r));
}
static void mat_perspective(float *m, float fovy_rad, float aspect, float zn, float zf){
    float f=1.0f/tanf(fovy_rad*0.5f); memset(m,0,sizeof(float)*16);
    m[0]=f/aspect; m[5]=f; m[10]=zf/(zn-zf); m[11]=-1.0f; m[14]=(zn*zf)/(zn-zf);
}
static void mat_rotation_x(float *m, float a){ mat_identity(m); float c=cosf(a),s=sinf(a); m[5]=c; m[6]=s; m[9]=-s; m[10]=c; }
static void mat_rotation_y(float *m, float a){ mat_identity(m); float c=cosf(a),s=sinf(a); m[0]=c; m[2]=-s; m[8]=s; m[10]=c; }
static void mat_translate(float *m, float x,float y,float z){ mat_identity(m); m[12]=x; m[13]=y; m[14]=z; }

static void dx_release(void *p){ if(p){ IUnknown_Release((IUnknown*)p); } }

static int dx_create_rtv(void){
    ID3D10Texture2D *back=NULL;
    static const GUID kIID_ID3D10Texture2D = {0x9b7e4c04u,0x342cu,0x4106u,{0xa1u,0x9fu,0x4fu,0x27u,0x04u,0xf6u,0x89u,0xf0u}};
    HRESULT hr = IDXGISwapChain_GetBuffer(g_swap, 0, &kIID_ID3D10Texture2D, (void**)&back);
    if(FAILED(hr) || !back) return 0;
    hr = ID3D10Device_CreateRenderTargetView(g_dev, (ID3D10Resource*)back, NULL, &g_rtv);
    ID3D10Texture2D_Release(back);
    if(FAILED(hr)) return 0;
    /* depth */
    D3D10_TEXTURE2D_DESC dd; memset(&dd,0,sizeof(dd));
    dd.Width=g_width; dd.Height=g_height; dd.MipLevels=1; dd.ArraySize=1;
    dd.Format=DXGI_FORMAT_D24_UNORM_S8_UINT; dd.SampleDesc.Count=1;
    dd.Usage=D3D10_USAGE_DEFAULT; dd.BindFlags=D3D10_BIND_DEPTH_STENCIL;
    hr = ID3D10Device_CreateTexture2D(g_dev, &dd, NULL, &g_depth);
    if(FAILED(hr)) { g_depth=NULL; g_dsv=NULL; return 1; }
    hr = ID3D10Device_CreateDepthStencilView(g_dev, (ID3D10Resource*)g_depth, NULL, &g_dsv);
    if(FAILED(hr)) { ID3D10Texture2D_Release(g_depth); g_depth=NULL; g_dsv=NULL; }
    return 1;
}

static void dx_release_rtv(void){
    if(g_dsv){ ID3D10DepthStencilView_Release(g_dsv); g_dsv=NULL; }
    if(g_depth){ ID3D10Texture2D_Release(g_depth); g_depth=NULL; }
    if(g_rtv){ ID3D10RenderTargetView_Release(g_rtv); g_rtv=NULL; }
}

static int dx_resize(int w, int h){
    if(!g_swap) return 0;
    if(w<1) w=1; if(h<1) h=1;
    g_width=w; g_height=h;
    update_gui_scale();
    dx_release_rtv();
    HRESULT hr = IDXGISwapChain_ResizeBuffers(g_swap, 1, (UINT)w, (UINT)h, DXGI_FORMAT_R8G8B8A8_UNORM, 0);
    if(FAILED(hr)) return 0;
    return dx_create_rtv();
}

static const char *HLSL_SRC =
"struct VSIn { float3 pos:POSITION; float2 uv:TEXCOORD; float4 col:COLOR; };\n"
"struct PSIn { float4 pos:SV_POSITION; float2 uv:TEXCOORD; float4 col:COLOR; };\n"
"cbuffer CB0 : register(b0) { float4x4 mvp; float4 tint; }\n"
"Texture2D tex0 : register(t0);\n"
"SamplerState smp0 : register(s0);\n"
"PSIn VSMain(VSIn i){ PSIn o; o.pos=mul(float4(i.pos,1.0),mvp); o.uv=i.uv; o.col=i.col*tint; return o; }\n"
"float4 PSMain(PSIn i):SV_Target{ float4 t=tex0.Sample(smp0,i.uv); return t*i.col; }\n";

static int dx_compile(const char *src, const char *entry, const char *profile, ID3DBlob **out){
    ID3DBlob *blob=NULL,*err=NULL;
    HRESULT hr = D3DCompile(src, strlen(src), "mcblood", NULL, NULL, entry, profile, D3DCOMPILE_ENABLE_STRICTNESS, 0, &blob, &err);
    if(err){ /* OutputDebugStringA((char*)ID3D10Blob_GetBufferPointer(err)); */ ID3D10Blob_Release(err); }
    if(FAILED(hr)){ if(blob) ID3D10Blob_Release(blob); return 0; }
    *out=blob; return 1;
}

static int dx_init_pipeline(void){
    ID3DBlob *vs=NULL,*ps=NULL;
    if(!dx_compile(HLSL_SRC,"VSMain","vs_4_0",&vs)) return 0;
    if(!dx_compile(HLSL_SRC,"PSMain","ps_4_0",&ps)){ ID3D10Blob_Release(vs); return 0; }
    HRESULT hr;
    hr = ID3D10Device_CreateVertexShader(g_dev, ID3D10Blob_GetBufferPointer(vs), ID3D10Blob_GetBufferSize(vs), &g_vs_2d);
    if(FAILED(hr)){ ID3D10Blob_Release(vs); ID3D10Blob_Release(ps); return 0; }
    hr = ID3D10Device_CreatePixelShader(g_dev, ID3D10Blob_GetBufferPointer(ps), ID3D10Blob_GetBufferSize(ps), &g_ps_2d);
    if(FAILED(hr)){ ID3D10Blob_Release(vs); ID3D10Blob_Release(ps); return 0; }
    D3D10_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D10_INPUT_PER_VERTEX_DATA,0},
        {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,12,D3D10_INPUT_PER_VERTEX_DATA,0},
        {"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,20,D3D10_INPUT_PER_VERTEX_DATA,0},
    };
    hr = ID3D10Device_CreateInputLayout(g_dev, layout, 3, ID3D10Blob_GetBufferPointer(vs), ID3D10Blob_GetBufferSize(vs), &g_il_2d);
    ID3D10Blob_Release(vs); ID3D10Blob_Release(ps);
    if(FAILED(hr)) return 0;

    /* dynamic vertex buffer */
    D3D10_BUFFER_DESC bd; memset(&bd,0,sizeof(bd));
    bd.ByteWidth = sizeof(Vtx) * 6 * 2048; /* enough for lots of quads */
    bd.Usage = D3D10_USAGE_DYNAMIC;
    bd.BindFlags = D3D10_BIND_VERTEX_BUFFER;
    bd.CPUAccessFlags = D3D10_CPU_ACCESS_WRITE;
    if(FAILED(ID3D10Device_CreateBuffer(g_dev,&bd,NULL,&g_vb_2d))) return 0;

    memset(&bd,0,sizeof(bd));
    bd.ByteWidth = sizeof(CBCube);
    bd.Usage = D3D10_USAGE_DYNAMIC;
    bd.BindFlags = D3D10_BIND_CONSTANT_BUFFER;
    bd.CPUAccessFlags = D3D10_CPU_ACCESS_WRITE;
    if(FAILED(ID3D10Device_CreateBuffer(g_dev,&bd,NULL,&g_cb_2d))) return 0;
    if(FAILED(ID3D10Device_CreateBuffer(g_dev,&bd,NULL,&g_cb_cube))) return 0;

    /* cube vb */
    memset(&bd,0,sizeof(bd));
    bd.ByteWidth = sizeof(Vtx) * 36;
    bd.Usage = D3D10_USAGE_DYNAMIC;
    bd.BindFlags = D3D10_BIND_VERTEX_BUFFER;
    bd.CPUAccessFlags = D3D10_CPU_ACCESS_WRITE;
    if(FAILED(ID3D10Device_CreateBuffer(g_dev,&bd,NULL,&g_vb_cube))) return 0;

    /* blend */
    D3D10_BLEND_DESC bdesc; memset(&bdesc,0,sizeof(bdesc));
    bdesc.BlendEnable[0]=TRUE;
    bdesc.SrcBlend=D3D10_BLEND_SRC_ALPHA;
    bdesc.DestBlend=D3D10_BLEND_INV_SRC_ALPHA;
    bdesc.BlendOp=D3D10_BLEND_OP_ADD;
    bdesc.SrcBlendAlpha=D3D10_BLEND_ONE;
    bdesc.DestBlendAlpha=D3D10_BLEND_INV_SRC_ALPHA;
    bdesc.BlendOpAlpha=D3D10_BLEND_OP_ADD;
    bdesc.RenderTargetWriteMask[0]=D3D10_COLOR_WRITE_ENABLE_ALL;
    if(FAILED(ID3D10Device_CreateBlendState(g_dev,&bdesc,&g_blend))) return 0;

    /* sampler point */
    D3D10_SAMPLER_DESC sd; memset(&sd,0,sizeof(sd));
    sd.Filter=D3D10_FILTER_MIN_MAG_MIP_POINT;
    sd.AddressU=sd.AddressV=sd.AddressW=D3D10_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD=D3D10_FLOAT32_MAX;
    if(FAILED(ID3D10Device_CreateSamplerState(g_dev,&sd,&g_sampler_point))) return 0;
    sd.Filter=D3D10_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU=sd.AddressV=sd.AddressW=D3D10_TEXTURE_ADDRESS_WRAP;
    if(FAILED(ID3D10Device_CreateSamplerState(g_dev,&sd,&g_sampler_linear))) return 0;

    /* rasterizer */
    D3D10_RASTERIZER_DESC rd; memset(&rd,0,sizeof(rd));
    rd.FillMode=D3D10_FILL_SOLID; rd.CullMode=D3D10_CULL_NONE; rd.DepthClipEnable=TRUE;
    if(FAILED(ID3D10Device_CreateRasterizerState(g_dev,&rd,&g_rast))) return 0;

    /* depth states */
    D3D10_DEPTH_STENCIL_DESC dsd; memset(&dsd,0,sizeof(dsd));
    dsd.DepthEnable=FALSE; dsd.DepthWriteMask=D3D10_DEPTH_WRITE_MASK_ZERO; dsd.DepthFunc=D3D10_COMPARISON_ALWAYS;
    if(FAILED(ID3D10Device_CreateDepthStencilState(g_dev,&dsd,&g_ds_off))) return 0;
    memset(&dsd,0,sizeof(dsd));
    dsd.DepthEnable=TRUE; dsd.DepthWriteMask=D3D10_DEPTH_WRITE_MASK_ALL; dsd.DepthFunc=D3D10_COMPARISON_LESS;
    if(FAILED(ID3D10Device_CreateDepthStencilState(g_dev,&dsd,&g_ds_on))) return 0;
    return 1;
}

typedef struct { ID3D10Texture2D *tex; ID3D10ShaderResourceView *srv; int w,h; } Tex;

static void tex_destroy(Tex *t){
    if(t->srv){ ID3D10ShaderResourceView_Release(t->srv); t->srv=NULL; }
    if(t->tex){ ID3D10Texture2D_Release(t->tex); t->tex=NULL; }
    t->w=t->h=0;
}

static int tex_create_rgba(Tex *t, const unsigned char *rgba, int w, int h){
    memset(t,0,sizeof(*t));
    D3D10_TEXTURE2D_DESC desc; memset(&desc,0,sizeof(desc));
    desc.Width=w; desc.Height=h; desc.MipLevels=1; desc.ArraySize=1;
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count=1; desc.Usage=D3D10_USAGE_DEFAULT;
    desc.BindFlags=D3D10_BIND_SHADER_RESOURCE;
    D3D10_SUBRESOURCE_DATA sd; memset(&sd,0,sizeof(sd));
    sd.pSysMem=rgba; sd.SysMemPitch=w*4;
    HRESULT hr = ID3D10Device_CreateTexture2D(g_dev,&desc,&sd,&t->tex);
    if(FAILED(hr)) return 0;
    D3D10_SHADER_RESOURCE_VIEW_DESC sv; memset(&sv,0,sizeof(sv));
    sv.Format=desc.Format; sv.ViewDimension=D3D10_SRV_DIMENSION_TEXTURE2D;
    sv.Texture2D.MipLevels=1;
    hr = ID3D10Device_CreateShaderResourceView(g_dev,(ID3D10Resource*)t->tex,&sv,&t->srv);
    if(FAILED(hr)){ tex_destroy(t); return 0; }
    t->w=w; t->h=h; return 1;
}

static Tex g_white_tex;

static int tex_make_white(void){
    unsigned char px[4] = {255,255,255,255};
    return tex_create_rgba(&g_white_tex, px, 1, 1);
}

/* ---- WIC PNG loader ---- */
static int load_png_file_rgba(const wchar_t *path, unsigned char **out_rgba, int *out_w, int *out_h){
    *out_rgba=NULL; *out_w=0; *out_h=0;
    IWICImagingFactory *fac=NULL;
    HRESULT hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void**)&fac);
    if(FAILED(hr) || !fac) return 0;
    IWICBitmapDecoder *dec=NULL;
    hr = IWICImagingFactory_CreateDecoderFromFilename(fac, path, NULL, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &dec);
    if(FAILED(hr) || !dec){ IWICImagingFactory_Release(fac); return 0; }
    IWICBitmapFrameDecode *frame=NULL;
    hr = IWICBitmapDecoder_GetFrame(dec, 0, &frame);
    if(FAILED(hr) || !frame){ IWICBitmapDecoder_Release(dec); IWICImagingFactory_Release(fac); return 0; }
    IWICFormatConverter *conv=NULL;
    hr = IWICImagingFactory_CreateFormatConverter(fac, &conv);
    if(FAILED(hr) || !conv){ IWICBitmapFrameDecode_Release(frame); IWICBitmapDecoder_Release(dec); IWICImagingFactory_Release(fac); return 0; }
    hr = IWICFormatConverter_Initialize(conv, (IWICBitmapSource*)frame, &GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, NULL, 0.0, WICBitmapPaletteTypeCustom);
    if(FAILED(hr)){ IWICFormatConverter_Release(conv); IWICBitmapFrameDecode_Release(frame); IWICBitmapDecoder_Release(dec); IWICImagingFactory_Release(fac); return 0; }
    UINT w=0,h=0; IWICFormatConverter_GetSize(conv,&w,&h);
    if(w==0||h==0||w>8192||h>8192){ IWICFormatConverter_Release(conv); IWICBitmapFrameDecode_Release(frame); IWICBitmapDecoder_Release(dec); IWICImagingFactory_Release(fac); return 0; }
    unsigned char *buf=(unsigned char*)malloc((size_t)w*(size_t)h*4);
    if(!buf){ IWICFormatConverter_Release(conv); IWICBitmapFrameDecode_Release(frame); IWICBitmapDecoder_Release(dec); IWICImagingFactory_Release(fac); return 0; }
    hr = IWICFormatConverter_CopyPixels(conv, NULL, w*4, w*h*4, buf);
    IWICFormatConverter_Release(conv); IWICBitmapFrameDecode_Release(frame); IWICBitmapDecoder_Release(dec); IWICImagingFactory_Release(fac);
    if(FAILED(hr)){ free(buf); return 0; }
    *out_rgba=buf; *out_w=(int)w; *out_h=(int)h; return 1;
}

static int tex_load_png(Tex *t, const wchar_t *path){
    unsigned char *rgba=NULL; int w=0,h=0;
    if(!load_png_file_rgba(path,&rgba,&w,&h)) return 0;
    int ok = tex_create_rgba(t, rgba, w, h);
    free(rgba);
    return ok;
}

static Vtx g_quadbuf[6 * 4096];
static int g_quadcount = 0;
static Tex *g_cur_tex = NULL;
static int g_cur_sampler_point = 1;

static void dx_set_viewport(float w, float h){
    D3D10_VIEWPORT vp; vp.TopLeftX=0; vp.TopLeftY=0; vp.Width=(UINT)w; vp.Height=(UINT)h; vp.MinDepth=0.0f; vp.MaxDepth=1.0f;
    ID3D10Device_RSSetViewports(g_dev, 1, &vp);
}

static void log_debug(const char *msg);
static void dx_setup_2d(void){
    ID3D10Device_OMSetRenderTargets(g_dev, 1, &g_rtv, g_dsv);
    dx_set_viewport((float)g_width,(float)g_height);
    ID3D10Device_OMSetBlendState(g_dev, g_blend, NULL, 0xffffffff);
    ID3D10Device_RSSetState(g_dev, g_rast);
    ID3D10Device_IASetInputLayout(g_dev, g_il_2d);
    ID3D10Device_IASetPrimitiveTopology(g_dev, D3D10_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D10Device_VSSetShader(g_dev, g_vs_2d);
    ID3D10Device_PSSetShader(g_dev, g_ps_2d);
    ID3D10Device_OMSetDepthStencilState(g_dev, g_ds_off, 0);
    /* always set ortho CB so 2D never inherits perspective */
    CBCube cb; mat_ortho(cb.mvp,(float)g_gui_w,(float)g_gui_h); cb.tint[0]=1;cb.tint[1]=1;cb.tint[2]=1;cb.tint[3]=1;
    void *cm=NULL;
    if(SUCCEEDED(ID3D10Buffer_Map(g_cb_cube, D3D10_MAP_WRITE_DISCARD, 0, &cm))){ memcpy(cm,&cb,sizeof(cb)); ID3D10Buffer_Unmap(g_cb_cube); }
    else { static int once=0; if(!once){ once=1; log_debug("cb_map_fail_2d"); } }
    ID3D10Device_VSSetConstantBuffers(g_dev,0,1,&g_cb_cube);
    ID3D10Device_PSSetConstantBuffers(g_dev,0,1,&g_cb_cube);
}

static void dx_begin_frame(void){
    float clear[4] = {0.1f,0.0f,0.0f,1.0f};
    ID3D10Device_ClearRenderTargetView(g_dev, g_rtv, clear);
    if(g_dsv) ID3D10Device_ClearDepthStencilView(g_dev, g_dsv, D3D10_CLEAR_DEPTH, 1.0f, 0);
    dx_setup_2d();
}

static void dx_flush_quads(void){
    if(g_quadcount<=0) return;
    if(!g_cur_tex || !g_cur_tex->srv) { g_quadcount=0; return; }
    void *mapped=NULL;
    if(SUCCEEDED(ID3D10Buffer_Map(g_vb_2d, D3D10_MAP_WRITE_DISCARD, 0, &mapped))){
        memcpy(mapped, g_quadbuf, sizeof(Vtx)*6*g_quadcount);
        ID3D10Buffer_Unmap(g_vb_2d);
    } else { g_quadcount=0; return; }
    UINT stride=sizeof(Vtx), offset=0;
    ID3D10Device_OMSetRenderTargets(g_dev, 1, &g_rtv, g_dsv);
    dx_set_viewport((float)g_width,(float)g_height);
    ID3D10Device_OMSetBlendState(g_dev, g_blend, NULL, 0xffffffff);
    ID3D10Device_RSSetState(g_dev, g_rast);
    ID3D10Device_IASetInputLayout(g_dev, g_il_2d);
    ID3D10Device_IASetPrimitiveTopology(g_dev, D3D10_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D10Device_VSSetShader(g_dev, g_vs_2d);
    ID3D10Device_PSSetShader(g_dev, g_ps_2d);
    ID3D10Device_IASetVertexBuffers(g_dev, 0, 1, &g_vb_2d, &stride, &offset);

    CBCube cb;
    mat_ortho(cb.mvp, (float)g_gui_w, (float)g_gui_h);
    cb.tint[0]=1;cb.tint[1]=1;cb.tint[2]=1;cb.tint[3]=1;
    void *cm=NULL;
    if(SUCCEEDED(ID3D10Buffer_Map(g_cb_cube, D3D10_MAP_WRITE_DISCARD, 0, &cm))){
        memcpy(cm, &cb, sizeof(cb));
        ID3D10Buffer_Unmap(g_cb_cube);
    } else {
        static int once=0; if(!once){ once=1; log_debug("cb_map_fail_flush"); }
    }
    ID3D10Device_VSSetConstantBuffers(g_dev, 0, 1, &g_cb_cube);
    ID3D10Device_PSSetConstantBuffers(g_dev, 0, 1, &g_cb_cube);
    ID3D10Device_PSSetShaderResources(g_dev, 0, 1, &g_cur_tex->srv);
    ID3D10SamplerState *smp = g_cur_sampler_point ? g_sampler_point : g_sampler_linear;
    ID3D10Device_PSSetSamplers(g_dev, 0, 1, &smp);
    ID3D10Device_OMSetDepthStencilState(g_dev, g_ds_off, 0);
    ID3D10Device_Draw(g_dev, (UINT)(6*g_quadcount), 0);
    g_quadcount=0;
}

static void dx_set_tex(Tex *t, int point){
    if(g_cur_tex != t || g_cur_sampler_point != point){
        dx_flush_quads();
        g_cur_tex = t;
        g_cur_sampler_point = point;
    }
}

static void dx_push_quad(Vtx a, Vtx b, Vtx c, Vtx d){
    if(g_quadcount >= 4090) dx_flush_quads();
    /* two tris: a,b,c and a,c,d */
    g_quadbuf[g_quadcount*6+0]=a;
    g_quadbuf[g_quadcount*6+1]=b;
    g_quadbuf[g_quadcount*6+2]=c;
    g_quadbuf[g_quadcount*6+3]=a;
    g_quadbuf[g_quadcount*6+4]=c;
    g_quadbuf[g_quadcount*6+5]=d;
    g_quadcount++;
}

static void draw_rect(float x,float y,float w,float h,float r,float g,float b,float a){
    dx_set_tex(&g_white_tex, 1);
    Vtx v0={x,y,0,0,0,r,g,b,a}; Vtx v1={x+w,y,0,1,0,r,g,b,a}; Vtx v2={x+w,y+h,0,1,1,r,g,b,a}; Vtx v3={x,y+h,0,0,1,r,g,b,a};
    dx_push_quad(v0,v1,v2,v3);
}

static void draw_tex(Tex *t, float x,float y,float w,float h, float u0,float v0,float u1,float v1, float r,float g,float b,float a, int point){
    if(!t || !t->srv) return;
    dx_set_tex(t, point);
    Vtx p0={x,y,0,u0,v0,r,g,b,a}; Vtx p1={x+w,y,0,u1,v0,r,g,b,a}; Vtx p2={x+w,y+h,0,u1,v1,r,g,b,a}; Vtx p3={x,y+h,0,u0,v1,r,g,b,a};
    dx_push_quad(p0,p1,p2,p3);
}

static void dx_draw_cube_face(Tex *t, Vtx *verts6, const float *mvp, float alpha){
    if(!t || !t->srv) return;
    /* set constants */
    CBCube cb; memcpy(cb.mvp, mvp, sizeof(float)*16);
    cb.tint[0]=1;cb.tint[1]=1;cb.tint[2]=1;cb.tint[3]=alpha;
    void *cm=NULL;
    if(SUCCEEDED(ID3D10Buffer_Map(g_cb_cube, D3D10_MAP_WRITE_DISCARD, 0, &cm))){ memcpy(cm,&cb,sizeof(cb)); ID3D10Buffer_Unmap(g_cb_cube); }
    /* upload verts */
    void *vm=NULL;
    if(SUCCEEDED(ID3D10Buffer_Map(g_vb_cube, D3D10_MAP_WRITE_DISCARD, 0, &vm))){ memcpy(vm, verts6, sizeof(Vtx)*6); ID3D10Buffer_Unmap(g_vb_cube); }
    UINT stride=sizeof(Vtx), offset=0;
    ID3D10Device_IASetVertexBuffers(g_dev,0,1,&g_vb_cube,&stride,&offset);
    ID3D10Device_IASetInputLayout(g_dev,g_il_2d);
    ID3D10Device_IASetPrimitiveTopology(g_dev,D3D10_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D10Device_VSSetShader(g_dev,g_vs_2d);
    ID3D10Device_PSSetShader(g_dev,g_ps_2d);
    ID3D10Device_VSSetConstantBuffers(g_dev,0,1,&g_cb_cube);
    ID3D10Device_PSSetConstantBuffers(g_dev,0,1,&g_cb_cube);
    ID3D10Device_PSSetShaderResources(g_dev,0,1,&t->srv);
    ID3D10SamplerState *smp=g_sampler_linear;
    ID3D10Device_PSSetSamplers(g_dev,0,1,&smp);
    ID3D10Device_OMSetDepthStencilState(g_dev,g_ds_off,0);
    ID3D10Device_Draw(g_dev,6,0);
}

static void draw_panorama(Tex pano[6], float spin_deg, float bob_deg){
    /* build projection like CubeMap: FOV 85, near 0.05, far 10, aspect from window */
    float aspect = (float)g_width / (float)g_height;
    if(aspect <= 0.001f) aspect = 1.0f;
    float proj[16]; mat_perspective(proj, 85.0f * (float)M_PI / 180.0f, aspect, 0.05f, 10.0f);
    float rx[16], ry[16], rpi[16], tmp[16], mvp[16];
    mat_rotation_x(rpi, (float)M_PI); /* flip like CubeMap */
    mat_rotation_x(rx, bob_deg * (float)M_PI / 180.0f);
    mat_rotation_y(ry, spin_deg * (float)M_PI / 180.0f);
    mat_mul(tmp, rx, rpi); /* rx * rpi */
    mat_mul(tmp, ry, tmp); /* ry * rx * rpi */
    mat_mul(mvp, proj, tmp);

    /* 6 faces. Each quad as 2 tris. UVs 0..1 */
    /* panorama_0 = +X, 1 = -X, 2 = +Y, 3 = -Y, 4 = +Z, 5 = -Z */
    /* +Z face (front) panorama_4 */
    {
        Vtx v[6] = {
            {-1,-1, 1, 0,1, 1,1,1,1}, {-1, 1, 1, 0,0, 1,1,1,1}, { 1, 1, 1, 1,0, 1,1,1,1},
            {-1,-1, 1, 0,1, 1,1,1,1}, { 1, 1, 1, 1,0, 1,1,1,1}, { 1,-1, 1, 1,1, 1,1,1,1},
        };
        dx_draw_cube_face(&pano[4], v, mvp, 1.0f);
    }
    /* +X face (right) panorama_0 */
    {
        Vtx v[6] = {
            { 1,-1, 1, 0,1, 1,1,1,1}, { 1, 1, 1, 0,0, 1,1,1,1}, { 1, 1,-1, 1,0, 1,1,1,1},
            { 1,-1, 1, 0,1, 1,1,1,1}, { 1, 1,-1, 1,0, 1,1,1,1}, { 1,-1,-1, 1,1, 1,1,1,1},
        };
        dx_draw_cube_face(&pano[0], v, mvp, 1.0f);
    }
    /* -Z face (back) panorama_5 */
    {
        Vtx v[6] = {
            { 1,-1,-1, 0,1, 1,1,1,1}, { 1, 1,-1, 0,0, 1,1,1,1}, {-1, 1,-1, 1,0, 1,1,1,1},
            { 1,-1,-1, 0,1, 1,1,1,1}, {-1, 1,-1, 1,0, 1,1,1,1}, {-1,-1,-1, 1,1, 1,1,1,1},
        };
        dx_draw_cube_face(&pano[5], v, mvp, 1.0f);
    }
    /* -X face (left) panorama_1 */
    {
        Vtx v[6] = {
            {-1,-1,-1, 0,1, 1,1,1,1}, {-1, 1,-1, 0,0, 1,1,1,1}, {-1, 1, 1, 1,0, 1,1,1,1},
            {-1,-1,-1, 0,1, 1,1,1,1}, {-1, 1, 1, 1,0, 1,1,1,1}, {-1,-1, 1, 1,1, 1,1,1,1},
        };
        dx_draw_cube_face(&pano[1], v, mvp, 1.0f);
    }
    /* -Y face (bottom) panorama_3 */
    {
        Vtx v[6] = {
            {-1,-1,-1, 0,1, 1,1,1,1}, {-1,-1, 1, 0,0, 1,1,1,1}, { 1,-1, 1, 1,0, 1,1,1,1},
            {-1,-1,-1, 0,1, 1,1,1,1}, { 1,-1, 1, 1,0, 1,1,1,1}, { 1,-1,-1, 1,1, 1,1,1,1},
        };
        dx_draw_cube_face(&pano[3], v, mvp, 1.0f);
    }
    /* +Y face (top) panorama_2 */
    {
        Vtx v[6] = {
            {-1, 1, 1, 0,1, 1,1,1,1}, {-1, 1,-1, 0,0, 1,1,1,1}, { 1, 1,-1, 1,0, 1,1,1,1},
            {-1, 1, 1, 0,1, 1,1,1,1}, { 1, 1,-1, 1,0, 1,1,1,1}, { 1, 1, 1, 1,1, 1,1,1,1},
        };
        dx_draw_cube_face(&pano[2], v, mvp, 1.0f);
    }

    /* restore 2D state for overlay drawing */
    dx_setup_2d();
}

/* ---------- Font (ascii.png 128x128, 16x16 grid = 8x8 cells) ---------- */
static Tex g_font;
static int g_font_ready = 0;
static int g_glyph_w[256];

static void font_set_default_widths(void){
    for(int i=0;i<256;i++) g_glyph_w[i]=6;
    for(int i=0;i<32;i++) g_glyph_w[i]=4;
    g_glyph_w[32]=4; /* space */
}

static void font_compute_widths_from_tex(void){
    /* We need the RGBA pixels; since we only have GPU tex, recompute from file is easier.
     * Instead we store widths during load. This function is a fallback. */
    font_set_default_widths();
}

static void font_compute_widths_from_rgba(const unsigned char *rgba, int imgW, int imgH){
    font_set_default_widths();
    int gw = imgW / 16;
    int gh = imgH / 16;
    if(gw < 1 || gh < 1) return;
    for(int ch=0; ch<256; ch++){
        int col = ch % 16;
        int row = ch / 16;
        int ox = col * gw;
        int oy = row * gh;
        int right = 0;
        for(int y=0;y<gh;y++){
            for(int x=0;x<gw;x++){
                int px = ox + x;
                int py = oy + y;
                if(px>=imgW || py>=imgH) continue;
                int a = rgba[(py*imgW + px)*4 + 3];
                if(a > 16){ if(x+1 > right) right = x+1; }
            }
        }
        int w = (int)((right / (gw/8.0f)) + 0.5f) + 1;
        if(w < 2) w = 2;
        if(w > 10) w = 10;
        if(ch == 32) w = 4;
        g_glyph_w[ch] = w;
    }
}

static int font_load(const wchar_t *pngPath){
    font_set_default_widths();
    unsigned char *rgba=NULL; int w=0,h=0;
    if(!load_png_file_rgba(pngPath,&rgba,&w,&h)) { g_font_ready=0; return 0; }
    font_compute_widths_from_rgba(rgba,w,h);
    int ok = tex_create_rgba(&g_font, rgba, w, h);
    free(rgba);
    g_font_ready = ok;
    return ok;
}

static int font_text_width(const char *text, float scale){
    if(!text) return 0;
    float w=0;
    for(const unsigned char *p=(const unsigned char*)text; *p; p++){
        int ch = *p;
        if(ch>=256) ch='?';
        w += g_glyph_w[ch] * scale;
    }
    return (int)w;
}

static void draw_text(const char *text, float x, float y, float scale, float r,float g,float b,float a, int shadow){
    if(!text) return;
    if(!g_font_ready || !g_font.srv){
        /* no font loaded: skip (should not happen after load) */
        return;
    }
    float cellW = (float)g_font.w / 16.0f;
    float cellH = (float)g_font.h / 16.0f;
    /* MC text shadow is +1,+1 scaled, darkened (0.25x) */
    for(int pass = shadow?0:1; pass < 2; pass++){
        float ox = (pass==0) ? scale : 0.0f;
        float oy = (pass==0) ? scale : 0.0f;
        float cr = (pass==0) ? r*0.25f : r;
        float cg = (pass==0) ? g*0.25f : g;
        float cb = (pass==0) ? b*0.25f : b;
        float cx = x + ox;
        for(const unsigned char *p=(const unsigned char*)text; *p; p++){
            int ch = *p;
            if(ch>=256) ch='?';
            int col = ch % 16;
            int row = ch / 16;
            float u0 = (col * cellW) / (float)g_font.w;
            float v0 = (row * cellH) / (float)g_font.h;
            float u1 = ((col+1) * cellW) / (float)g_font.w;
            float v1 = ((row+1) * cellH) / (float)g_font.h;
            /* draw 8x8 glyph scaled */
            draw_tex(&g_font, cx, y+oy, 8.0f*scale, 8.0f*scale, u0,v0,u1,v1, cr,cg,cb,a, 1);
            cx += g_glyph_w[ch] * scale;
        }
    }
}

static void draw_text_centered(const char *text, float cx, float y, float scale, float r,float g,float b,float a, int shadow){
    int w = font_text_width(text, scale);
    draw_text(text, cx - w*0.5f, y, scale, r,g,b,a, shadow);
}

/* ---------- UI ---------- */
typedef enum { SCR_TITLE=0, SCR_SINGLEPLAYER, SCR_CREATE_WORLD, SCR_MULTIPLAYER, SCR_ADD_SERVER, SCR_DIRECT_CONNECT, SCR_OPTIONS, SCR_SOUND_OPTIONS, SCR_VIDEO_SETTINGS, SCR_CONTROLS, SCR_LANGUAGE, SCR_ACCESSIBILITY, SCR_SKIN, SCR_CREDITS, SCR_GAME, SCR_PAUSE, SCR_INVENTORY } ScreenId;

static ScreenId g_screen = SCR_TITLE;
static ScreenId g_prev_screen = SCR_TITLE;
static float g_panorama_spin = 0.0f;
static int g_splash_idx = 0;
static char g_modal[256] = {0};
static int g_modal_open = 0;
static int g_return_to_pause = 0;

/* widgets */
typedef struct { float x,y,w,h; char label[96]; int enabled; int hovered; int pressed; } UiBtn;
static UiBtn g_btns[MAX_BTNS]; static int g_btn_count=0;

typedef struct { float x,y,w,h; char label[96]; float value; float vmin,vmax; int dragging; int hovered; char fmt[32]; } UiSlider;
static UiSlider g_sliders[MAX_SLIDERS]; static int g_slider_count=0;

typedef struct { float x,y,w,h; char label[96]; int value; char option_a[32]; char option_b[32]; char option_c[32]; char option_d[32]; int opt_count; } UiToggle;
static UiToggle g_toggles[MAX_TOGGLES]; static int g_toggle_count=0;

typedef struct { float x,y,w,h; char label[64]; char value[128]; int focused; int maxlen; } UiTextInput;
static UiTextInput g_inputs[MAX_TEXTINPUTS]; static int g_input_count=0;

static int g_rebind_index = -1; /* controls keybind capture */

static const char *SPLASHES[] = {
    "100% Blood 0.0.28!",
    "Maazstudio 26.4.1!",
    "Zero Garbage Collection!",
    "DX10 + Blood!",
    "1:1-ish, clean-room!",
    "Also try Minecraft!"
};
static const int SPLASH_COUNT = 6;

/* settings state */
static float g_opt_fov = 70.0f;
static float g_opt_master_vol = 100.0f;
static float g_opt_music_vol = 100.0f;
static float g_opt_blocks_vol = 100.0f;
static float g_opt_hostile_vol = 100.0f;
static float g_opt_players_vol = 100.0f;
static float g_opt_ui_vol = 100.0f;
static int g_opt_gui_scale = 0; /* 0=Auto,1=Small,2=Normal,3=Large */
static float g_opt_framerate = 120.0f;
static int g_opt_vsync = 1;
static float g_opt_render_distance = 12.0f;
static float g_opt_sensitivity = 100.0f;

/* create world state */
static char g_world_name[128] = "New World";
static int g_world_gamemode = 0; /* 0 survival 1 creative 2 hardcore */
static int g_world_difficulty = 2; /* 0 peaceful 1 easy 2 normal 3 hard */
/* add server state */
static char g_server_name[128] = "Minecraft Server";
static char g_server_addr[128] = "";

static void ui_clear(void){
    g_btn_count=0; g_slider_count=0; g_toggle_count=0; g_input_count=0;
    g_rebind_index = -1;
}
static int ui_add_btn(float x,float y,float w,float h,const char *label,int enabled){
    if(g_btn_count>=MAX_BTNS) return -1;
    UiBtn *b=&g_btns[g_btn_count]; memset(b,0,sizeof(*b));
    b->x=x;b->y=y;b->w=w;b->h=h; strncpy(b->label,label,sizeof(b->label)-1); b->enabled=enabled;
    return g_btn_count++;
}
static int ui_add_slider(float x,float y,float w,float h,const char *label,float vmin,float vmax,float value,const char *fmt){
    if(g_slider_count>=MAX_SLIDERS) return -1;
    UiSlider *s=&g_sliders[g_slider_count]; memset(s,0,sizeof(*s));
    s->x=x;s->y=y;s->w=w;s->h=h; strncpy(s->label,label,sizeof(s->label)-1);
    s->vmin=vmin;s->vmax=vmax;s->value=value; strncpy(s->fmt,fmt,sizeof(s->fmt)-1);
    return g_slider_count++;
}
static int ui_add_toggle(float x,float y,float w,float h,const char *label,int opt_count,const char *a,const char *b,const char *c,const char *d,int value){
    if(g_toggle_count>=MAX_TOGGLES) return -1;
    UiToggle *t=&g_toggles[g_toggle_count]; memset(t,0,sizeof(*t));
    t->x=x;t->y=y;t->w=w;t->h=h; strncpy(t->label,label,sizeof(t->label)-1);
    t->opt_count=opt_count; t->value=value;
    if(a) strncpy(t->option_a,a,31); if(b) strncpy(t->option_b,b,31); if(c) strncpy(t->option_c,c,31); if(d) strncpy(t->option_d,d,31);
    return g_toggle_count++;
}
static int ui_add_input(float x,float y,float w,float h,const char *label,const char *value,int maxlen){
    if(g_input_count>=MAX_TEXTINPUTS) return -1;
    UiTextInput *in=&g_inputs[g_input_count]; memset(in,0,sizeof(*in));
    in->x=x;in->y=y;in->w=w;in->h=h; strncpy(in->label,label,sizeof(in->label)-1);
    strncpy(in->value,value,sizeof(in->value)-1); in->maxlen=maxlen;
    return g_input_count++;
}

/* textures for UI */
static Tex g_tex_panorama[6];
static int g_panorama_ok = 0;
static Tex g_tex_overlay;
static int g_overlay_ok = 0;
static Tex g_tex_logo;
static int g_logo_ok = 0;
static Tex g_tex_edition;
static int g_edition_ok = 0;
static Tex g_tex_btn;
static Tex g_tex_btn_hi;
static Tex g_tex_btn_dis;
static int g_btn_tex_ok = 0;
static Tex g_tex_slider;
static Tex g_tex_slider_handle;
static Tex g_tex_slider_handle_hi;
static int g_slider_tex_ok = 0;
static Tex g_tex_options_bg;
static int g_options_bg_ok = 0;
static Tex g_tex_menu_bg;
static int g_menu_bg_ok = 0;

static int point_in(float mx,float my,float x,float y,float w,float h){
    return mx>=x && mx<x+w && my>=y && my<y+h;
}

static void draw_mc_button(UiBtn *b){
    /* Minecraft button: 200x20 standard. Use texture if available, else draw programmatic. */
    float x=b->x,y=b->y,w=b->w,h=b->h;
    int hovered = b->hovered && b->enabled;
    Tex *tex = NULL;
    if(g_btn_tex_ok){
        if(!b->enabled) tex=&g_tex_btn_dis;
        else if(hovered) tex=&g_tex_btn_hi;
        else tex=&g_tex_btn;
    }
    if(tex && tex->srv){
        /* MC button textures are 200x20 in modern versions; draw stretched to w,h */
        draw_tex(tex, x,y,w,h, 0,0,1,1, 1,1,1,1, 1);
    } else {
        /* programmatic MC-style button */
        float bg = b->enabled ? (hovered ? 0.35f : 0.25f) : 0.15f;
        draw_rect(x,y,w,h, bg,bg,bg+0.05f, 0.85f);
        /* border */
        draw_rect(x,y,w,1, 0.0f,0.0f,0.0f,1);
        draw_rect(x,y+h-1,w,1, 0.0f,0.0f,0.0f,1);
        draw_rect(x,y,1,h, 0.0f,0.0f,0.0f,1);
        draw_rect(x+w-1,y,1,h, 0.0f,0.0f,0.0f,1);
        float top = b->enabled ? (hovered ? 0.75f : 0.65f) : 0.35f;
        draw_rect(x+1,y+1,w-2,1, top,top,top,1);
        draw_rect(x+1,y+h-2,w-2,1, 0.15f,0.15f,0.15f,1);
    }
    /* label */
    float tr = b->enabled ? (hovered ? 1.0f : 0.9f) : 0.5f;
    float tg = b->enabled ? (hovered ? 1.0f : 0.9f) : 0.5f;
    float tb = b->enabled ? (hovered ? 0.6f : 0.9f) : 0.5f; /* yellowish when hovered like MC */
    if(hovered && b->enabled){ tr=1.0f; tg=1.0f; tb=0.62f; }
    int tw = font_text_width(b->label, 1.0f);
    float tx = x + (w - tw) * 0.5f;
    float ty = y + (h - 8) * 0.5f;
    draw_text(b->label, tx, ty, 1.0f, tr,tg,tb,1.0f, 1);
}

static void draw_mc_slider(UiSlider *s){
    /* background track like button */
    UiBtn fake; memset(&fake,0,sizeof(fake));
    fake.x=s->x; fake.y=s->y; fake.w=s->w; fake.h=s->h; fake.enabled=1; fake.hovered=s->hovered; fake.label[0]=0;
    /* draw track */
    if(g_btn_tex_ok && g_tex_btn_dis.srv){
        draw_tex(&g_tex_btn_dis, s->x,s->y,s->w,s->h, 0,0,1,1, 1,1,1,1, 1);
    } else {
        draw_rect(s->x,s->y,s->w,s->h, 0.15f,0.15f,0.18f,0.9f);
        draw_rect(s->x,s->y,s->w,1,0,0,0,1); draw_rect(s->x,s->y+s->h-1,s->w,1,0,0,0,1);
        draw_rect(s->x,s->y,1,s->h,0,0,0,1); draw_rect(s->x+s->w-1,s->y,1,s->h,0,0,0,1);
    }
    /* handle */
    float t = (s->value - s->vmin) / (s->vmax - s->vmin + 0.0001f);
    if(t<0) t=0; if(t>1) t=1;
    float handleW = 8.0f;
    float hx = s->x + t * (s->w - handleW);
    if(g_slider_tex_ok && g_tex_slider_handle.srv){
        Tex *ht = (s->hovered||s->dragging) ? &g_tex_slider_handle_hi : &g_tex_slider_handle;
        if(!ht->srv) ht=&g_tex_slider_handle;
        draw_tex(ht, hx, s->y, handleW, s->h, 0,0,1,1, 1,1,1,1, 1);
    } else {
        float hg = (s->hovered||s->dragging) ? 0.55f : 0.4f;
        draw_rect(hx, s->y, handleW, s->h, hg,hg,hg+0.05f, 1.0f);
        draw_rect(hx, s->y, handleW, 1, 0.9f,0.9f,0.9f,1);
        draw_rect(hx, s->y+s->h-1, handleW, 1, 0.1f,0.1f,0.1f,1);
    }
    /* label */
    char buf[160];
    /* format value */
    if(strcmp(s->fmt,"pct")==0) _snprintf(buf,sizeof(buf), "%s: %d%%", s->label, (int)(s->value+0.5f));
    else if(strcmp(s->fmt,"int")==0) _snprintf(buf,sizeof(buf), "%s: %d", s->label, (int)(s->value+0.5f));
    else if(strcmp(s->fmt,"fov")==0) _snprintf(buf,sizeof(buf), "%s: %d", s->label, (int)(s->value+0.5f));
    else if(strcmp(s->fmt,"chunks")==0) _snprintf(buf,sizeof(buf), "%s: %d chunks", s->label, (int)(s->value+0.5f));
    else _snprintf(buf,sizeof(buf), "%s: %.0f", s->label, s->value);
    buf[sizeof(buf)-1]=0;
    int tw = font_text_width(buf, 1.0f);
    float tx = s->x + (s->w - tw) * 0.5f;
    float ty = s->y + (s->h - 8) * 0.5f;
    draw_text(buf, tx, ty, 1.0f, 1,1,1,1, 1);
}

static const char* toggle_value_str(UiToggle *t){
    int v = t->value % (t->opt_count>0?t->opt_count:1);
    if(v==0) return t->option_a;
    if(v==1) return t->option_b;
    if(v==2) return t->option_c;
    return t->option_d;
}

static void draw_mc_toggle(UiToggle *t){
    UiBtn fake; memset(&fake,0,sizeof(fake));
    fake.x=t->x; fake.y=t->y; fake.w=t->w; fake.h=t->h; fake.enabled=1; fake.hovered=point_in((float)gui_mouse_x(),(float)gui_mouse_y(),t->x,t->y,t->w,t->h);
    strncpy(fake.label, "", sizeof(fake.label));
    draw_mc_button(&fake);
    char buf[160];
    _snprintf(buf,sizeof(buf), "%s: %s", t->label, toggle_value_str(t));
    buf[sizeof(buf)-1]=0;
    int tw = font_text_width(buf, 1.0f);
    float tx = t->x + (t->w - tw) * 0.5f;
    float ty = t->y + (t->h - 8) * 0.5f;
    float tr=1,tg=1,tb=fake.hovered?0.62f:1.0f;
    draw_text(buf, tx, ty, 1.0f, tr,tg,tb,1, 1);
}

static void draw_mc_input(UiTextInput *in){
    draw_rect(in->x, in->y, in->w, in->h, 0.0f,0.0f,0.0f,0.8f);
    float border = in->focused ? 1.0f : 0.6f;
    draw_rect(in->x,in->y,in->w,1,border,border,border,1);
    draw_rect(in->x,in->y+in->h-1,in->w,1,border,border,border,1);
    draw_rect(in->x,in->y,1,in->h,border,border,border,1);
    draw_rect(in->x+in->w-1,in->y,1,in->h,border,border,border,1);
    draw_text(in->label, in->x, in->y - 10, 1.0f, 0.7f,0.7f,0.7f,1, 1);
    char buf[160]; _snprintf(buf,sizeof(buf), "%s%s", in->value, (in->focused ? "_" : ""));
    draw_text(buf, in->x+4, in->y + (in->h-8)*0.5f, 1.0f, 1,1,1,1, 0);
}

/* ---------- Asset extraction ---------- */
static char g_jar_path[MAX_PATH*2] = {0};
static char g_assets_dir[MAX_PATH*2] = {0};
static char g_cache_dir[MAX_PATH*2] = {0};
static int g_assets_ready = 0;

static int file_exists_a(const char *path){ DWORD a = GetFileAttributesA(path); return (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY)); }
static int dir_exists_a(const char *path){ DWORD a = GetFileAttributesA(path); return (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)); }

static void join_path(char *out, size_t outsz, const char *a, const char *b){
    if(!a) a=""; if(!b) b="";
    _snprintf(out, outsz, "%s\\%s", a, b);
    out[outsz-1] = 0;
}

static void find_jar_and_assets(void){
    const char *appdata = getenv("APPDATA");
    if(!appdata) return;
    char cand[MAX_PATH*2];

    /* Prefer Migurinth 26.4.1 jar */
    _snprintf(cand,sizeof(cand), "%s\\Migurinth\\meta\\versions\\26.4.1\\26.4.1.jar", appdata);
    if(file_exists_a(cand)) { strncpy(g_jar_path,cand,sizeof(g_jar_path)-1); g_jar_path[sizeof(g_jar_path)-1]=0; }

    if(!g_jar_path[0]){
        _snprintf(cand,sizeof(cand), "%s\\.minecraft\\versions\\26.4.1\\26.4.1.jar", appdata);
        if(file_exists_a(cand)) { strncpy(g_jar_path,cand,sizeof(g_jar_path)-1); g_jar_path[sizeof(g_jar_path)-1]=0; }
    }

    /* assets root (Migurinth first) */
    _snprintf(cand,sizeof(cand), "%s\\Migurinth\\meta\\assets", appdata);
    if(dir_exists_a(cand)) { strncpy(g_assets_dir,cand,sizeof(g_assets_dir)-1); g_assets_dir[sizeof(g_assets_dir)-1]=0; }
    if(!g_assets_dir[0]){
        _snprintf(cand,sizeof(cand), "%s\\.minecraft\\assets", appdata);
        if(dir_exists_a(cand)) { strncpy(g_assets_dir,cand,sizeof(g_assets_dir)-1); g_assets_dir[sizeof(g_assets_dir)-1]=0; }
    }
}

static void ensure_cache_dir(void){
    char tmp[MAX_PATH*2];
    DWORD n = GetTempPathA((DWORD)sizeof(tmp), tmp);
    if(n == 0 || n >= sizeof(tmp)) { strcpy(tmp, ".\\"); }
    _snprintf(g_cache_dir,sizeof(g_cache_dir), "%smcblood_assets_2641", tmp);
    g_cache_dir[sizeof(g_cache_dir)-1]=0;
    CreateDirectoryA(g_cache_dir, NULL);
}

static void run_powershell_hidden(const char *script){
    char tmp[MAX_PATH*2]; GetTempPathA((DWORD)sizeof(tmp), tmp);
    char sp[MAX_PATH*2]; _snprintf(sp,sizeof(sp), "%smcblood_extract.ps1", tmp); sp[sizeof(sp)-1]=0;
    FILE *f = fopen(sp, "wb");
    if(!f) return;
    fwrite(script,1,strlen(script),f);
    fclose(f);
    char cmd[4096];
    _snprintf(cmd,sizeof(cmd), "-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"%s\"", sp);
    cmd[sizeof(cmd)-1]=0;
    SHELLEXECUTEINFOA sei; memset(&sei,0,sizeof(sei));
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    sei.lpVerb = "open";
    sei.lpFile = "powershell.exe";
    sei.lpParameters = cmd;
    sei.nShow = SW_HIDE;
    if(ShellExecuteExA(&sei)){
        WaitForSingleObject(sei.hProcess, 60000);
        CloseHandle(sei.hProcess);
    }
    DeleteFileA(sp);
}

static void log_debug(const char *msg){
    char p[MAX_PATH*2];
    char tmp[MAX_PATH*2]; GetTempPathA((DWORD)sizeof(tmp), tmp);
    _snprintf(p,sizeof(p), "%smcblood_debug.log", tmp); p[sizeof(p)-1]=0;
    FILE *f = fopen(p, "ab");
    if(f){ fputs(msg, f); fputs("\n", f); fclose(f); }
}

static void extract_assets_from_jar(void){
    if(!g_jar_path[0] || !g_cache_dir[0]) return;
    char marker[MAX_PATH*2]; join_path(marker,sizeof(marker), g_cache_dir, "extract_v2.ok");
    char pano0[MAX_PATH*2]; join_path(pano0,sizeof(pano0), g_cache_dir, "panorama_0.png");
    /* Re-extract if no v2 marker OR panorama_0 is missing/tiny placeholder (1x1 jar stub). */
    int need = 1;
    if(file_exists_a(marker) && file_exists_a(pano0)){
        FILE *pf = fopen(pano0, "rb");
        if(pf){ fseek(pf,0,SEEK_END); long sz = ftell(pf); fclose(pf); if(sz > 1024) need = 0; }
    }
    if(!need) { g_assets_ready = 1; return; }

    char script[16384];
    _snprintf(script,sizeof(script),
        "$ErrorActionPreference='SilentlyContinue'\n"
        "Add-Type -AssemblyName System.IO.Compression.FileSystem\n"
        "$jar = '%s'\n"
        "$out = '%s'\n"
        "$entries = @(\n"
        " 'assets/minecraft/textures/gui/title/background/panorama_0.png',\n"
        " 'assets/minecraft/textures/gui/title/background/panorama_1.png',\n"
        " 'assets/minecraft/textures/gui/title/background/panorama_2.png',\n"
        " 'assets/minecraft/textures/gui/title/background/panorama_3.png',\n"
        " 'assets/minecraft/textures/gui/title/background/panorama_4.png',\n"
        " 'assets/minecraft/textures/gui/title/background/panorama_5.png',\n"
        " 'assets/minecraft/textures/gui/title/background/panorama_overlay.png',\n"
        " 'assets/minecraft/textures/gui/title/minecraft.png',\n"
        " 'assets/minecraft/textures/gui/title/edition.png',\n"
        " 'assets/minecraft/textures/font/ascii.png',\n"
        " 'assets/minecraft/textures/gui/sprites/widget/button.png',\n"
        " 'assets/minecraft/textures/gui/sprites/widget/button_disabled.png',\n"
        " 'assets/minecraft/textures/gui/sprites/widget/button_highlighted.png',\n"
        " 'assets/minecraft/textures/gui/sprites/widget/slider.png',\n"
        " 'assets/minecraft/textures/gui/sprites/widget/slider_handle.png',\n"
        " 'assets/minecraft/textures/gui/sprites/widget/slider_handle_highlighted.png',\n"
        " 'assets/minecraft/textures/gui/options_background.png',\n"
        " 'assets/minecraft/textures/gui/menu_background.png',\n"
        " 'assets/minecraft/textures/gui/inworld_menu_background.png',\n"
        " 'assets/minecraft/textures/gui/sprites/icon/accessibility.png',\n"
        " 'assets/minecraft/textures/gui/sprites/icon/language.png',\n"
        " 'assets/minecraft/textures/block/grass_block_top.png',\n"
        " 'assets/minecraft/textures/block/grass_block_side.png',\n"
        " 'assets/minecraft/textures/block/dirt.png',\n"
        " 'assets/minecraft/textures/block/stone.png',\n"
        " 'assets/minecraft/textures/block/oak_planks.png',\n"
        " 'assets/minecraft/textures/block/oak_log.png',\n"
        " 'assets/minecraft/textures/block/oak_log_top.png'\n"
        ")\n"
        "try {\n"
        "  $z = [System.IO.Compression.ZipFile]::OpenRead($jar)\n"
        "  foreach($n in $entries){\n"
        "    $e = $z.Entries | Where-Object { $_.FullName -eq $n } | Select-Object -First 1\n"
        "    if($e){\n"
        "      $dest = Join-Path $out ([System.IO.Path]::GetFileName($n))\n"
        "      if($n -like '*inworld_menu_background*'){ $dest = Join-Path $out 'inworld_menu_background.png' }\n"
        "      elseif($n -like '*menu_background*'){ $dest = Join-Path $out 'menu_background.png' }\n"
        "      elseif($n -like '*options_background*'){ $dest = Join-Path $out 'options_background.png' }\n"
        "      [System.IO.Compression.ZipFileExtensions]::ExtractToFile($e, $dest, $true)\n"
        "    }\n"
        "  }\n"
        "  $z.Dispose()\n"
        "} catch {}\n",
        g_jar_path, g_cache_dir);
    run_powershell_hidden(script);

    /* Try to extract assets from asset objects (indexes/36.json -> objects/<2>/<hash>) */
    if(g_assets_dir[0]){
        char script2[16384];
        _snprintf(script2,sizeof(script2),
            "$ErrorActionPreference='SilentlyContinue'\n"
            "$assets='%s'\n"
            "$out='%s'\n"
            "$idxPath = Join-Path $assets 'indexes/36.json'\n"
            "if(!(Test-Path $idxPath)){ $idxPath = Join-Path $assets 'indexes/17.json' }\n"
            "if(!(Test-Path $idxPath)){ $idxPath = (Get-ChildItem (Join-Path $assets 'indexes') -Filter '*.json' -EA SilentlyContinue | Sort-Object Length -Desc | Select-Object -First 1).FullName }\n"
            "function Copy-Obj([string]$key,[string]$destName,[switch]$onlyIfMissing,[switch]$onlyIfSmall){\n"
            "  $dest = Join-Path $out $destName\n"
            "  if($onlyIfMissing -and (Test-Path $dest)){ return }\n"
            "  if($onlyIfSmall -and (Test-Path $dest)){ $sz=(Get-Item $dest).Length; if($sz -gt 2048){ return } }\n"
            "  $o = $j.objects.$key; if(!$o){ return }\n"
            "  $hash = [string]$o.hash; if(!$hash){ return }\n"
            "  $h2 = $hash.Substring(0,2)\n"
            "  $src = Join-Path $assets ('objects/' + $h2 + '/' + $hash)\n"
            "  if(Test-Path $src){ Copy-Item $src $dest -Force }\n"
            "}\n"
            "if($idxPath -and (Test-Path $idxPath)){\n"
            "  $j = Get-Content $idxPath -Raw | ConvertFrom-Json\n"
            "  # click sound\n"
            "  Copy-Obj 'minecraft/sounds/ui/button/click.ogg' 'click.ogg'\n"
            "  if(!(Test-Path (Join-Path $out 'click.ogg'))){ Copy-Obj 'minecraft/sounds/random/click.ogg' 'click.ogg' }\n"
            "  # panoramas: jar may contain 1x1 placeholders in 26.4.1, prefer real asset objects\n"
            "  Copy-Obj 'minecraft/textures/gui/title/background/panorama_0.png' 'panorama_0.png' -onlyIfSmall\n"
            "  Copy-Obj 'minecraft/textures/gui/title/background/panorama_1.png' 'panorama_1.png' -onlyIfSmall\n"
            "  Copy-Obj 'minecraft/textures/gui/title/background/panorama_2.png' 'panorama_2.png' -onlyIfSmall\n"
            "  Copy-Obj 'minecraft/textures/gui/title/background/panorama_3.png' 'panorama_3.png' -onlyIfSmall\n"
            "  Copy-Obj 'minecraft/textures/gui/title/background/panorama_4.png' 'panorama_4.png' -onlyIfSmall\n"
            "  Copy-Obj 'minecraft/textures/gui/title/background/panorama_5.png' 'panorama_5.png' -onlyIfSmall\n"
            "  Copy-Obj 'minecraft/textures/gui/title/background/panorama_overlay.png' 'panorama_overlay.png' -onlyIfSmall\n"
            "  # common GUI textures (fill missing)\n"
            "  Copy-Obj 'minecraft/textures/gui/options_background.png' 'options_background.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/gui/menu_background.png' 'menu_background.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/gui/inworld_menu_background.png' 'inworld_menu_background.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/gui/title/minecraft.png' 'minecraft.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/gui/sprites/widget/button.png' 'button.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/gui/sprites/widget/button_disabled.png' 'button_disabled.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/gui/sprites/widget/button_highlighted.png' 'button_highlighted.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/gui/sprites/widget/slider.png' 'slider.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/gui/sprites/widget/slider_handle.png' 'slider_handle.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/gui/sprites/widget/slider_handle_highlighted.png' 'slider_handle_highlighted.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/gui/sprites/icon/accessibility.png' 'accessibility.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/gui/sprites/icon/language.png' 'language.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/font/ascii.png' 'ascii.png' -onlyIfMissing\n"
            "  # block textures\n"
            "  Copy-Obj 'minecraft/textures/block/grass_block_top.png' 'grass_block_top.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/block/grass_block_side.png' 'grass_block_side.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/block/dirt.png' 'dirt.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/block/stone.png' 'stone.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/block/oak_planks.png' 'oak_planks.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/block/oak_log.png' 'oak_log.png' -onlyIfMissing\n"
            "  Copy-Obj 'minecraft/textures/block/oak_log_top.png' 'oak_log_top.png' -onlyIfMissing\n"
            "}\n",
            g_assets_dir, g_cache_dir);
        run_powershell_hidden(script2);
    }

    /* mark extraction complete */
    char marker2[MAX_PATH*2]; join_path(marker2,sizeof(marker2), g_cache_dir, "extract_v2.ok");
    FILE *mf = fopen(marker2, "wb"); if(mf){ fputs("ok\n", mf); fclose(mf); }
    char panochk[MAX_PATH*2]; join_path(panochk,sizeof(panochk), g_cache_dir, "panorama_0.png");
    g_assets_ready = file_exists_a(panochk);
}

/* ---------- Sound ---------- */
static unsigned char *g_click_wav = NULL;
static int g_click_wav_size = 0;
static int g_click_loaded = 0;
static char g_click_ogg_path[MAX_PATH*2] = {0};

static void build_click_wav(void){
    /* Synthesize a short Minecraft-like UI click: 16-bit mono 44100Hz ~70ms */
    int sr = 44100;
    int samples = (int)(sr * 0.07f); /* 70ms */
    int dataSize = samples * 2;
    int fileSize = 44 + dataSize;
    unsigned char *buf = (unsigned char*)malloc(fileSize);
    if(!buf) return;
    memset(buf,0,fileSize);
    /* RIFF header */
    memcpy(buf+0, "RIFF",4);
    *(uint32_t*)(buf+4) = (uint32_t)(fileSize-8);
    memcpy(buf+8,"WAVE",4);
    memcpy(buf+12,"fmt ",4);
    *(uint32_t*)(buf+16)=16; /* fmt chunk size */
    *(uint16_t*)(buf+20)=1;  /* PCM */
    *(uint16_t*)(buf+22)=1;  /* mono */
    *(uint32_t*)(buf+24)=(uint32_t)sr;
    *(uint32_t*)(buf+28)=(uint32_t)(sr*2);
    *(uint16_t*)(buf+32)=2;  /* block align */
    *(uint16_t*)(buf+34)=16; /* bits */
    memcpy(buf+36,"data",4);
    *(uint32_t*)(buf+40)=(uint32_t)dataSize;
    /* samples: sharp click + quick decay */
    int16_t *pcm = (int16_t*)(buf+44);
    unsigned int seed = 2463534242u;
    for(int i=0;i<samples;i++){
        float t = (float)i / (float)samples;
        float env = expf(-t * 28.0f);
        /* mix of a low thump and a higher tick */
        float wave = sinf(2.0f*(float)M_PI*180.0f*(float)i/(float)sr) * 0.6f
                   + sinf(2.0f*(float)M_PI*900.0f*(float)i/(float)sr) * 0.25f;
        /* add a bit of noise at start */
        seed = seed * 1664525u + 1013904223u;
        float noise = ((int)(seed>>16) & 0x7fff) / 32768.0f - 0.5f;
        float nenv = expf(-t * 60.0f);
        float v = (wave * env + noise * nenv * 0.4f);
        if(v>1) v=1; if(v<-1) v=-1;
        pcm[i] = (int16_t)(v * 28000.0f);
    }
    g_click_wav = buf;
    g_click_wav_size = fileSize;
}

static void sound_init(void){
    build_click_wav();
    /* check for extracted ogg (we can't decode but can try mci) */
    char p[MAX_PATH*2]; join_path(p,sizeof(p), g_cache_dir, "click.ogg");
    if(file_exists_a(p)) { strncpy(g_click_ogg_path,p,sizeof(g_click_ogg_path)-1); }
    g_click_loaded = 1;
}

static void play_click(void){
    if(g_click_wav && g_click_wav_size>0){
        PlaySoundA((LPCSTR)g_click_wav, NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
    } else {
        MessageBeep(MB_OK);
    }
}

static float g_time_s = 0.0f;
static int g_last_click_frame = 0;

/* drip particles for logo */
typedef struct { float x,y,vy,len,life,maxlife,w; } Drip;
static Drip g_drips[64];
static int g_drips_inited = 0;

static void drips_init(void){
    if(g_drips_inited) return;
    memset(g_drips,0,sizeof(g_drips));
    unsigned int seed=12345;
    for(int i=0;i<64;i++){
        seed = seed*1664525u+1013904223u;
        g_drips[i].x = 60.0f + (float)(seed % 500);
        seed = seed*1664525u+1013904223u;
        g_drips[i].y = 70.0f + (float)(seed % 10);
        seed = seed*1664525u+1013904223u;
        g_drips[i].maxlife = 2.0f + (float)(seed%100)/40.0f;
        g_drips[i].life = (float)(seed%100)/100.0f * g_drips[i].maxlife;
        g_drips[i].vy = 8.0f + (float)(seed%40);
        g_drips[i].len = 4.0f + (float)(seed%12);
        g_drips[i].w = 1.0f + (float)(seed%2);
    }
    g_drips_inited=1;
}
static void drips_update_draw(float dt, float baseX, float baseY, float titleW){
    drips_init();
    unsigned int seed=999;
    for(int i=0;i<48;i++){
        Drip *d=&g_drips[i];
        d->life += dt;
        if(d->life > d->maxlife){
            seed = seed*1664525u+1013904223u + i*77;
            d->x = baseX + 10.0f + (float)(seed % (int)(titleW-20.0f));
            d->y = baseY + 28.0f + (float)((seed>>8)%6);
            d->life = 0;
            d->maxlife = 1.5f + (float)((seed>>16)%100)/50.0f;
            d->vy = 10.0f + (float)((seed>>12)%30);
            d->len = 5.0f + (float)((seed>>20)%16);
            d->w = 2.0f;
        }
        /* draw drip: hanging drop */
        float t = d->life / d->maxlife;
        float dropY = d->y + t*t * d->vy * 3.0f;
        float alpha = 1.0f - t*0.8f;
        if(alpha<0) alpha=0;
        /* stem */
        draw_rect(d->x, d->y, d->w, (dropY - d->y) + d->len*0.3f, 0.55f,0.02f,0.02f, alpha*0.8f);
        /* drop head */
        draw_rect(d->x-0.5f, dropY, d->w+1.0f, d->len, 0.75f,0.05f,0.05f, alpha);
        draw_rect(d->x, dropY+d->len, d->w, 2.0f, 0.6f,0.02f,0.02f, alpha*0.7f);
    }
}

static void draw_blood_logo(float cx, float y, float t){
    if(g_logo_ok && g_tex_logo.srv){
        /* Real MC logo texture, tinted crimson for Blood Edition */
        float lw = 274.0f;
        float lh = lw * ((float)g_tex_logo.h / (float)g_tex_logo.w);
        if(lh < 20.0f) lh = 44.0f;
        if(lh > 90.0f) lh = 60.0f;
        float lx = cx - lw * 0.5f;
        /* shadow */
        draw_tex(&g_tex_logo, lx+2.0f, y+2.0f, lw, lh, 0,0,1,1, 0.20f,0.0f,0.0f,1.0f, 1);
        /* main crimson tint */
        draw_tex(&g_tex_logo, lx, y, lw, lh, 0,0,1,1, 0.86f,0.12f,0.12f,1.0f, 1);
        /* subtle highlight */
        draw_tex(&g_tex_logo, lx, y-1.0f, lw, lh, 0,0,1,1, 1.0f,0.30f,0.30f,0.18f, 1);

        /* BLOOD EDITION subtitle */
        const char *sub = "BLOOD EDITION";
        float ss = 1.5f;
        int sw = font_text_width(sub, ss);
        float sx = cx - sw*0.5f;
        float sy = y + lh + 2.0f;
        draw_text(sub, sx+1, sy+1, ss, 0.1f,0.0f,0.0f,1,0);
        draw_text(sub, sx, sy, ss, 0.95f,0.15f,0.12f,1,0);

        /* drips from logo */
        drips_update_draw(0.016f, lx + 10.0f, y, lw - 20.0f);
        return;
    }
    /* Fallback: text logo */
    const char *title = "MINECRAFT";
    float scale = 4.0f;
    int tw = font_text_width(title, scale);
    float x = cx - tw*0.5f;
    /* shadow / depth */
    draw_text(title, x+3, y+3, scale, 0.15f,0.0f,0.0f, 1.0f, 0);
    draw_text(title, x+2, y+2, scale, 0.25f,0.0f,0.0f, 1.0f, 0);
    /* main crimson */
    draw_text(title, x, y, scale, 0.78f,0.06f,0.06f, 1.0f, 0);
    /* highlight */
    draw_text(title, x, y-1, scale, 0.95f,0.15f,0.15f, 0.25f, 0);

    /* BLOOD EDITION subtitle */
    const char *sub = "BLOOD EDITION";
    float ss = 2.0f;
    int sw = font_text_width(sub, ss);
    float sx = cx - sw*0.5f;
    float sy = y + 40.0f;
    draw_text(sub, sx+2, sy+2, ss, 0.1f,0.0f,0.0f,1,0);
    draw_text(sub, sx, sy, ss, 0.95f,0.15f,0.12f,1,0);

    /* drips from title */
    drips_update_draw(0.016f, x, y, (float)tw);
}

static void draw_splash(float cx, float y, float t){
    const char *sp = SPLASHES[g_splash_idx % SPLASH_COUNT];
    float pulse = 1.0f + sinf(t * 4.0f) * 0.05f;
    float scale = 1.0f * pulse;
    int tw = font_text_width(sp, scale);
    /* draw rotated-ish by just drawing at an angle offset (no rotation in our 2D quads, so fake with position) */
    /* MC splash is rotated -22.5 degrees and bobs. We'll approximate with a slight diagonal offset feel by placing it. */
    float sx = cx + 90.0f - tw*0.5f;
    float sy = y + 10.0f + sinf(t*4.0f)*2.0f;
    draw_text(sp, sx+1, sy+1, scale, 0.25f,0.25f,0.0f,1,0);
    draw_text(sp, sx, sy, scale, 1.0f,1.0f,0.33f,1,0);
}

static void open_modal(const char *msg){
    strncpy(g_modal, msg, sizeof(g_modal)-1);
    g_modal[sizeof(g_modal)-1]=0;
    g_modal_open = 1;
}


/* ============================================================
 *  In-game sandbox: flat world + player physics + inventory + combat
 *  (Milestone C/D-lite playable mode, entered from title menus)
 * ============================================================ */

#define GW 64
#define GH 64
#define GD 64

static unsigned char g_world[GW*GH*GD];
static int g_world_ready = 0;

static float g_px=32.5f, g_py=6.0f, g_pz=32.5f;
static float g_pvx=0, g_pvy=0, g_pvz=0;
static float g_pyaw=0.8f, g_ppitch= -0.25f;
static int g_p_on_ground = 0;
static int g_p_health = 20;
static int g_p_hurt_ticks = 0;
static int g_game_mode = 0; /* 0 survival 1 creative */

static int g_hotbar_sel = 0;
static int g_inv_open = 0;
static int g_last_mouse_x = 0;
static int g_last_mouse_y = 0;
static int g_mouse_dx_accum = 0;
static int g_mouse_dy_accum = 0;

typedef struct { const char *name; int block_id; int is_weapon; float damage; } ItemDef;
static ItemDef g_hotbar[9] = {
    {"Grass Block", 1, 0, 1.0f},
    {"Dirt", 2, 0, 1.0f},
    {"Stone", 3, 0, 1.0f},
    {"Oak Planks", 4, 0, 1.0f},
    {"Oak Log", 5, 0, 1.0f},
    {"Iron Sword", 0, 1, 6.0f},
    {"Iron Pickaxe", 0, 1, 4.0f},
    {"Iron Axe", 0, 1, 5.0f},
    {"Bow", 0, 1, 3.0f}
};

typedef struct { float x,y,z; float hp; int alive; float respawn; float hurt; } Dummy;
static Dummy g_dummy = { 36.5f, 5.0f, 36.5f, 20.0f, 1, 0.0f, 0.0f };

static Tex g_tex_grass_top;
static Tex g_tex_grass_side;
static Tex g_tex_dirt;
static Tex g_tex_stone;
static Tex g_tex_planks;
static Tex g_tex_log_side;
static Tex g_tex_log_top;
static int g_block_tex_ready = 0;

static unsigned char world_get(int x,int y,int z){
    if(x<0||x>=GW||y<0||y>=GH||z<0||z>=GD) return 0;
    return g_world[(y*GD + z)*GW + x];
}
static void world_set(int x,int y,int z,unsigned char b){
    if(x<0||x>=GW||y<0||y>=GH||z<0||z>=GD) return;
    g_world[(y*GD + z)*GW + x]=b;
}

static void world_gen_flat(void){
    memset(g_world,0,sizeof(g_world));
    for(int z=0;z<GD;z++){
        for(int x=0;x<GW;x++){
            world_set(x,0,z,7); /* bedrock */
            world_set(x,1,z,2); /* dirt */
            world_set(x,2,z,2); /* dirt */
            world_set(x,3,z,2); /* dirt */
            world_set(x,4,z,1); /* grass */
        }
    }
    /* a few trees for visual reference */
    int txs[3]={28,38,20}; int tzs[3]={28,24,40};
    for(int i=0;i<3;i++){
        int tx=txs[i], tz=tzs[i];
        for(int ty=5; ty<=8; ty++) world_set(tx,ty,tz,5);
        for(int dx=-2;dx<=2;dx++) for(int dz=-2;dz<=2;dz++) for(int ty=8;ty<=10;ty++){
            if(abs(dx)+abs(dz) > 3) continue;
            if(world_get(tx+dx,ty,tz+dz)==0) world_set(tx+dx,ty,tz+dz,6);
        }
        world_set(tx,9,tz,5);
    }
    g_world_ready = 1;
}

static void load_tex_if_exists(Tex *t, const char *name);

static void load_block_textures(void){
    /* try extracted jar textures */
    load_tex_if_exists(&g_tex_grass_top, "grass_block_top.png");
    load_tex_if_exists(&g_tex_grass_side, "grass_block_side.png");
    load_tex_if_exists(&g_tex_dirt, "dirt.png");
    load_tex_if_exists(&g_tex_stone, "stone.png");
    load_tex_if_exists(&g_tex_planks, "oak_planks.png");
    load_tex_if_exists(&g_tex_log_side, "oak_log.png");
    load_tex_if_exists(&g_tex_log_top, "oak_log_top.png");
    g_block_tex_ready = (g_tex_dirt.srv!=NULL || g_tex_stone.srv!=NULL || g_tex_grass_top.srv!=NULL);
}

static Tex* tex_for_block_face(int block, int face){
    /* face: 0=top 1=bottom 2=side */
    if(block==1){ if(face==0) return g_tex_grass_top.srv?&g_tex_grass_top:(g_tex_dirt.srv?&g_tex_dirt:NULL); if(face==1) return g_tex_dirt.srv?&g_tex_dirt:NULL; return g_tex_grass_side.srv?&g_tex_grass_side:(g_tex_grass_top.srv?&g_tex_grass_top:NULL); }
    if(block==2) return g_tex_dirt.srv?&g_tex_dirt:NULL;
    if(block==3) return g_tex_stone.srv?&g_tex_stone:NULL;
    if(block==4) return g_tex_planks.srv?&g_tex_planks:NULL;
    if(block==5){ if(face==0||face==1) return g_tex_log_top.srv?&g_tex_log_top:(g_tex_log_side.srv?&g_tex_log_side:NULL); return g_tex_log_side.srv?&g_tex_log_side:NULL; }
    if(block==6) return g_tex_grass_top.srv?&g_tex_grass_top:(g_tex_planks.srv?&g_tex_planks:NULL); /* leaves fallback */
    if(block==7) return g_tex_stone.srv?&g_tex_stone:NULL; /* bedrock fallback */
    return g_tex_dirt.srv?&g_tex_dirt:NULL;
}

static void block_color(int block, float *r,float *g,float *b){
    if(block==1){ *r=0.45f; *g=0.75f; *b=0.32f; return; }
    if(block==2){ *r=0.55f; *g=0.38f; *b=0.26f; return; }
    if(block==3){ *r=0.55f; *g=0.55f; *b=0.55f; return; }
    if(block==4){ *r=0.72f; *g=0.58f; *b=0.36f; return; }
    if(block==5){ *r=0.45f; *g=0.34f; *b=0.20f; return; }
    if(block==6){ *r=0.22f; *g=0.55f; *b=0.20f; return; }
    if(block==7){ *r=0.20f; *g=0.20f; *b=0.20f; return; }
    *r=1;*g=1;*b=1;
}

static int is_solid_block(unsigned char b){ return b!=0; }

static float clampf(float v,float a,float b){ if(v<a) return a; if(v>b) return b; return v; }

static int aabb_intersects_world(float x,float y,float z,float hw,float hh){
    /* player AABB centered x/z, y is feet */
    int minx=(int)floorf(x-hw); int maxx=(int)floorf(x+hw);
    int miny=(int)floorf(y);     int maxy=(int)floorf(y+hh-0.001f);
    int minz=(int)floorf(z-hw); int maxz=(int)floorf(z+hw);
    for(int iy=miny;iy<=maxy;iy++) for(int iz=minz;iz<=maxz;iz++) for(int ix=minx;ix<=maxx;ix++){
        if(is_solid_block(world_get(ix,iy,iz))) return 1;
    }
    return 0;
}

static void player_move_axis(float dx,float dy,float dz){
    float hw=0.3f; float hh=1.8f;
    /* X */
    g_px += dx;
    if(aabb_intersects_world(g_px,g_py,g_pz,hw,hh)){
        g_px -= dx;
        g_pvx = 0;
    }
    /* Z */
    g_pz += dz;
    if(aabb_intersects_world(g_px,g_py,g_pz,hw,hh)){
        g_pz -= dz;
        g_pvz = 0;
    }
    /* Y */
    g_py += dy;
    if(aabb_intersects_world(g_px,g_py,g_pz,hw,hh)){
        g_py -= dy;
        if(dy < 0){ g_p_on_ground = 1; }
        g_pvy = 0;
    } else {
        if(dy < 0) g_p_on_ground = 0;
    }
}

static void game_reset_player(void){
    g_px=32.5f; g_py=6.0f; g_pz=32.5f;
    g_pvx=0; g_pvy=0; g_pvz=0;
    g_pyaw=0.8f; g_ppitch=-0.25f;
    g_p_on_ground=0;
    g_p_health=20;
    g_p_hurt_ticks=0;
}

static void ui_build_screen(void);

static void game_enter(void){
    if(!g_world_ready) world_gen_flat();
    load_block_textures();
    game_reset_player();
    g_dummy.x=36.5f; g_dummy.y=5.0f; g_dummy.z=36.5f; g_dummy.hp=20.0f; g_dummy.alive=1; g_dummy.respawn=0; g_dummy.hurt=0;
    g_inv_open = 0;
    g_mouse_captured = 1;
    g_last_mouse_x = g_mouse_x;
    g_last_mouse_y = g_mouse_y;
    g_return_to_pause = 0;
    ShowCursor(FALSE);
    g_screen = SCR_GAME;
}

static void game_pause(void){
    g_mouse_captured = 0;
    ShowCursor(TRUE);
    g_screen = SCR_PAUSE;
    ui_build_screen();
}

static void dx_draw_face3d(Tex *t, Vtx *verts6, const float *mvp, float r,float g,float b,float a){
    if(!t || !t->srv){ /* use white */ t=&g_white_tex; }
    CBCube cb; memcpy(cb.mvp, mvp, sizeof(float)*16);
    cb.tint[0]=r; cb.tint[1]=g; cb.tint[2]=b; cb.tint[3]=a;
    void *cm=NULL;
    if(SUCCEEDED(ID3D10Buffer_Map(g_cb_cube, D3D10_MAP_WRITE_DISCARD, 0, &cm))){ memcpy(cm,&cb,sizeof(cb)); ID3D10Buffer_Unmap(g_cb_cube); }
    void *vm=NULL;
    if(SUCCEEDED(ID3D10Buffer_Map(g_vb_cube, D3D10_MAP_WRITE_DISCARD, 0, &vm))){ memcpy(vm, verts6, sizeof(Vtx)*6); ID3D10Buffer_Unmap(g_vb_cube); }
    UINT stride=sizeof(Vtx), offset=0;
    ID3D10Device_IASetVertexBuffers(g_dev,0,1,&g_vb_cube,&stride,&offset);
    ID3D10Device_IASetInputLayout(g_dev,g_il_2d);
    ID3D10Device_IASetPrimitiveTopology(g_dev,D3D10_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D10Device_VSSetShader(g_dev,g_vs_2d);
    ID3D10Device_PSSetShader(g_dev,g_ps_2d);
    ID3D10Device_VSSetConstantBuffers(g_dev,0,1,&g_cb_cube);
    ID3D10Device_PSSetConstantBuffers(g_dev,0,1,&g_cb_cube);
    ID3D10Device_PSSetShaderResources(g_dev,0,1,&t->srv);
    ID3D10SamplerState *smp=g_sampler_point;
    ID3D10Device_PSSetSamplers(g_dev,0,1,&smp);
    ID3D10Device_OMSetDepthStencilState(g_dev,g_ds_on,0);
    ID3D10Device_Draw(g_dev,6,0);
}

static void game_build_mvp(float *out){
    float aspect = (float)g_width / (float)g_height;
    if(aspect <= 0.001f) aspect=1.0f;
    float proj[16]; mat_perspective(proj, g_opt_fov * (float)M_PI / 180.0f, aspect, 0.05f, 120.0f);
    float rx[16], ry[16], t[16], tmp[16], view[16];
    mat_rotation_x(rx, -g_ppitch);
    mat_rotation_y(ry, -g_pyaw);
    /* view = rx * ry * translate(-pos) */
    float eyeY = g_py + 1.62f;
    mat_identity(t); t[12] = -g_px; t[13] = -eyeY; t[14] = -g_pz;
    mat_mul(tmp, ry, t);
    mat_mul(view, rx, tmp);
    mat_mul(out, proj, view);
}

static void draw_block_face(int x,int y,int z,int face, const float *mvp){
    /* face: 0=+Y top,1=-Y bottom,2=+Z south,3=-Z north,4=+X east,5=-X west */
    int b = world_get(x,y,z);
    if(b==0) return;
    Tex *tex = tex_for_block_face(b, face==0?0:(face==1?1:2));
    float cr,cg,cb; block_color(b,&cr,&cg,&cb);
    float shade = 1.0f;
    if(face==0) shade=1.0f;
    else if(face==1) shade=0.5f;
    else if(face==2 || face==3) shade=0.8f;
    else shade=0.65f;
    /* tint green for grass top */
    if(b==1 && face==0){ cr=0.52f; cg=0.86f; cb=0.38f; }
    else if(b==6){ cr=0.35f; cg=0.75f; cb=0.30f; }
    cr*=shade; cg*=shade; cb*=shade;
    float x0=(float)x, y0=(float)y, z0=(float)z, x1=x0+1, y1=y0+1, z1=z0+1;
    Vtx v[6];
    if(face==0){ /* top +Y */
        Vtx a={x0,y1,z1,0,1,1,1,1,1}; Vtx bb={x1,y1,z1,1,1,1,1,1,1}; Vtx c={x1,y1,z0,1,0,1,1,1,1}; Vtx d={x0,y1,z0,0,0,1,1,1,1};
        v[0]=a;v[1]=bb;v[2]=c;v[3]=a;v[4]=c;v[5]=d;
    } else if(face==1){ /* bottom -Y */
        Vtx a={x0,y0,z0,0,1,1,1,1,1}; Vtx bb={x1,y0,z0,1,1,1,1,1,1}; Vtx c={x1,y0,z1,1,0,1,1,1,1}; Vtx d={x0,y0,z1,0,0,1,1,1,1};
        v[0]=a;v[1]=bb;v[2]=c;v[3]=a;v[4]=c;v[5]=d;
    } else if(face==2){ /* +Z */
        Vtx a={x0,y0,z1,0,1,1,1,1,1}; Vtx bb={x1,y0,z1,1,1,1,1,1,1}; Vtx c={x1,y1,z1,1,0,1,1,1,1}; Vtx d={x0,y1,z1,0,0,1,1,1,1};
        v[0]=a;v[1]=bb;v[2]=c;v[3]=a;v[4]=c;v[5]=d;
    } else if(face==3){ /* -Z */
        Vtx a={x1,y0,z0,0,1,1,1,1,1}; Vtx bb={x0,y0,z0,1,1,1,1,1,1}; Vtx c={x0,y1,z0,1,0,1,1,1,1}; Vtx d={x1,y1,z0,0,0,1,1,1,1};
        v[0]=a;v[1]=bb;v[2]=c;v[3]=a;v[4]=c;v[5]=d;
    } else if(face==4){ /* +X */
        Vtx a={x1,y0,z1,0,1,1,1,1,1}; Vtx bb={x1,y0,z0,1,1,1,1,1,1}; Vtx c={x1,y1,z0,1,0,1,1,1,1}; Vtx d={x1,y1,z1,0,0,1,1,1,1};
        v[0]=a;v[1]=bb;v[2]=c;v[3]=a;v[4]=c;v[5]=d;
    } else { /* -X */
        Vtx a={x0,y0,z0,0,1,1,1,1,1}; Vtx bb={x0,y0,z1,1,1,1,1,1,1}; Vtx c={x0,y1,z1,1,0,1,1,1,1}; Vtx d={x0,y1,z0,0,0,1,1,1,1};
        v[0]=a;v[1]=bb;v[2]=c;v[3]=a;v[4]=c;v[5]=d;
    }
    if(!tex || !tex->srv) tex = &g_white_tex;
    dx_draw_face3d(tex, v, mvp, cr,cg,cb,1.0f);
}

static void draw_dummy(const float *mvp){
    if(!g_dummy.alive) return;
    /* simple red/green box */
    float x0=g_dummy.x-0.3f, x1=g_dummy.x+0.3f;
    float y0=g_dummy.y, y1=g_dummy.y+1.8f;
    float z0=g_dummy.z-0.3f, z1=g_dummy.z+0.3f;
    float r=0.2f, g=0.75f, b=0.25f;
    if(g_dummy.hurt > 0) { r=1.0f; g=0.3f; b=0.3f; }
    Tex *tex=&g_white_tex;
    Vtx v[6];
    /* front */
    Vtx a={x0,y0,z1,0,1,1,1,1,1}; Vtx bb={x1,y0,z1,1,1,1,1,1,1}; Vtx c={x1,y1,z1,1,0,1,1,1,1}; Vtx d={x0,y1,z1,0,0,1,1,1,1};
    v[0]=a;v[1]=bb;v[2]=c;v[3]=a;v[4]=c;v[5]=d; dx_draw_face3d(tex,v,mvp,r,g,b,1);
    /* back */
    a=(Vtx){x1,y0,z0,0,1,1,1,1,1}; bb=(Vtx){x0,y0,z0,1,1,1,1,1,1}; c=(Vtx){x0,y1,z0,1,0,1,1,1,1}; d=(Vtx){x1,y1,z0,0,0,1,1,1,1};
    v[0]=a;v[1]=bb;v[2]=c;v[3]=a;v[4]=c;v[5]=d; dx_draw_face3d(tex,v,mvp,r*0.8f,g*0.8f,b*0.8f,1);
    /* left */
    a=(Vtx){x0,y0,z0,0,1,1,1,1,1}; bb=(Vtx){x0,y0,z1,1,1,1,1,1,1}; c=(Vtx){x0,y1,z1,1,0,1,1,1,1}; d=(Vtx){x0,y1,z0,0,0,1,1,1,1};
    v[0]=a;v[1]=bb;v[2]=c;v[3]=a;v[4]=c;v[5]=d; dx_draw_face3d(tex,v,mvp,r*0.7f,g*0.7f,b*0.7f,1);
    /* right */
    a=(Vtx){x1,y0,z1,0,1,1,1,1,1}; bb=(Vtx){x1,y0,z0,1,1,1,1,1,1}; c=(Vtx){x1,y1,z0,1,0,1,1,1,1}; d=(Vtx){x1,y1,z1,0,0,1,1,1,1};
    v[0]=a;v[1]=bb;v[2]=c;v[3]=a;v[4]=c;v[5]=d; dx_draw_face3d(tex,v,mvp,r*0.7f,g*0.7f,b*0.7f,1);
    /* top */
    a=(Vtx){x0,y1,z1,0,1,1,1,1,1}; bb=(Vtx){x1,y1,z1,1,1,1,1,1,1}; c=(Vtx){x1,y1,z0,1,0,1,1,1,1}; d=(Vtx){x0,y1,z0,0,0,1,1,1,1};
    v[0]=a;v[1]=bb;v[2]=c;v[3]=a;v[4]=c;v[5]=d; dx_draw_face3d(tex,v,mvp,r,g,b,1);
}

static void game_render_3d(void){
    float mvp[16]; game_build_mvp(mvp);
    /* sky is clear color already */
    /* draw blocks near player */
    int px=(int)floorf(g_px), py=(int)floorf(g_py), pz=(int)floorf(g_pz);
    int r=20;
    for(int y=0;y<GH;y++){
        if(y < py-r || y > py+r) continue;
        for(int z=pz-r; z<=pz+r; z++){
            for(int x=px-r; x<=px+r; x++){
                unsigned char b = world_get(x,y,z);
                if(b==0) continue;
                /* only exposed faces */
                if(world_get(x,y+1,z)==0) draw_block_face(x,y,z,0,mvp);
                if(world_get(x,y-1,z)==0) draw_block_face(x,y,z,1,mvp);
                if(world_get(x,y,z+1)==0) draw_block_face(x,y,z,2,mvp);
                if(world_get(x,y,z-1)==0) draw_block_face(x,y,z,3,mvp);
                if(world_get(x+1,y,z)==0) draw_block_face(x,y,z,4,mvp);
                if(world_get(x-1,y,z)==0) draw_block_face(x,y,z,5,mvp);
            }
        }
    }
    draw_dummy(mvp);
    /* restore 2D */
    dx_setup_2d();
}

static void game_render_hud(void){
    /* crosshair */
    float cx=g_gui_w*0.5f, cy=g_gui_h*0.5f;
    draw_rect(cx-8,cy-1,16,2, 1,1,1,0.9f);
    draw_rect(cx-1,cy-8,2,16, 1,1,1,0.9f);

    /* hotbar */
    int slotW=40, slotH=40;
    int totalW=9*slotW;
    int x0=(g_gui_w-totalW)/2;
    int y0=g_gui_h-50;
    for(int i=0;i<9;i++){
        int sx=x0+i*slotW;
        int sel = (i==g_hotbar_sel);
        draw_rect((float)sx,(float)y0,(float)slotW,(float)slotH, 0,0,0,0.45f);
        /* border */
        float br=sel?1.0f:0.35f; float bg=sel?1.0f:0.35f; float bb=sel?1.0f:0.35f;
        draw_rect((float)sx,(float)y0,(float)slotW,1,br,bg,bb,1);
        draw_rect((float)sx,(float)(y0+slotH-1),(float)slotW,1,br,bg,bb,1);
        draw_rect((float)sx,(float)y0,1,(float)slotH,br,bg,bb,1);
        draw_rect((float)(sx+slotW-1),(float)y0,1,(float)slotH,br,bg,bb,1);
        /* item icon (simple colored block / weapon label) */
        ItemDef *it=&g_hotbar[i];
        if(it->block_id>0){
            float r,g,b; block_color(it->block_id,&r,&g,&b);
            draw_rect((float)sx+8,(float)y0+8,24,24,r,g,b,1);
        } else {
            /* weapon icon */
            const char *ic = "?";
            if(strstr(it->name,"Sword")) ic="S";
            else if(strstr(it->name,"Pickaxe")) ic="P";
            else if(strstr(it->name,"Axe")) ic="A";
            else if(strstr(it->name,"Bow")) ic="B";
            draw_text(ic, (float)sx+16, (float)y0+14, 2.0f, 0.9f,0.9f,0.9f,1,1);
        }
        /* slot number */
        char nb[2]; nb[0]=(char)('1'+i); nb[1]=0;
        draw_text(nb, (float)sx+2, (float)y0+2, 0.75f, 0.8f,0.8f,0.8f,1,0);
    }

    /* selected item name */
    draw_text_centered(g_hotbar[g_hotbar_sel].name, g_gui_w*0.5f, (float)(y0-14), 1.0f, 1,1,1,1,1);

    /* health hearts */
    int hx = x0;
    int hy = y0 - 12;
    for(int i=0;i<10;i++){
        int hpv = (i+1)*2;
        float r=(g_p_health >= hpv-1)?1.0f:0.2f;
        float g=(g_p_health >= hpv)?0.1f:0.1f;
        float b=(g_p_health >= hpv)?0.1f:0.1f;
        if(g_p_health < hpv-1) { r=0.25f; g=0.1f; b=0.1f; }
        draw_rect((float)(hx + i*8), (float)hy, 7, 7, r, g, b, 1.0f);
    }

    /* debug line */
    char buf[256];
    _snprintf(buf,sizeof(buf), "MCBlood 26.4.1 Flat World | XYZ: %.1f %.1f %.1f | Mode: %s", g_px,g_py,g_pz, g_game_mode==0?"Survival":"Creative");
    buf[255]=0;
    draw_text(buf, 4, 4, 1.0f, 1,1,1,1, 1);
    draw_text("WASD move  SPACE jump  LMB attack/break  RMB place  1-9 hotbar  E inventory  ESC pause", 4, 16, 1.0f, 0.85f,0.85f,0.85f,1, 1);

    /* target dummy status */
    if(g_dummy.alive){
        _snprintf(buf,sizeof(buf), "Dummy: %.0f HP (hit with weapon to test combat)", g_dummy.hp);
        draw_text(buf, 4, 28, 1.0f, 0.6f,1.0f,0.6f,1,1);
    } else {
        _snprintf(buf,sizeof(buf), "Dummy: respawning %.1fs", g_dummy.respawn);
        draw_text(buf, 4, 28, 1.0f, 1.0f,0.7f,0.3f,1,1);
    }
}

static void game_render_inventory(void){
    /* dim background */
    draw_rect(0,0,(float)g_gui_w,(float)g_gui_h,0,0,0,0.55f);
    int panelW = 360; int panelH = 220;
    int px0 = (g_gui_w-panelW)/2;
    int py0 = (g_gui_h-panelH)/2;
    draw_rect((float)px0,(float)py0,(float)panelW,(float)panelH, 0.35f,0.35f,0.35f,0.96f);
    draw_rect((float)px0,(float)py0,(float)panelW,2,0.8f,0.8f,0.8f,1);
    draw_rect((float)px0,(float)(py0+panelH-2),(float)panelW,2,0.2f,0.2f,0.2f,1);
    draw_text_centered("Inventory", g_gui_w*0.5f, (float)py0+10, 1.0f, 1,1,1,1,1);

    /* simple 9x3 grid */
    int slot=36;
    int gx = px0 + (panelW - 9*slot)/2;
    int gy = py0 + 40;
    for(int row=0;row<3;row++){
        for(int col=0;col<9;col++){
            int idx=row*9+col;
            int sx=gx+col*slot; int sy=gy+row*slot;
            draw_rect((float)sx,(float)sy,(float)slot-2,(float)slot-2,0.15f,0.15f,0.15f,1);
            /* fill first row with hotbar items */
            if(row==2){
                ItemDef *it=&g_hotbar[col];
                if(it->block_id>0){ float r,g,b; block_color(it->block_id,&r,&g,&b); draw_rect((float)sx+6,(float)sy+6,22,22,r,g,b,1); }
                else { const char *ic = strstr(it->name,"Sword")?"S":strstr(it->name,"Pickaxe")?"P":strstr(it->name,"Axe")?"A":"B"; draw_text(ic,(float)sx+12,(float)sy+10,2,1,1,1,1,1); }
            } else if(row==0 && col<5){
                /* some blocks */
                int bid = col+1; float r,g,b; block_color(bid,&r,&g,&b); draw_rect((float)sx+6,(float)sy+6,22,22,r,g,b,1);
            }
        }
    }
    draw_text_centered("E to close | 1-9 select hotbar | LMB attack/break | RMB place", g_gui_w*0.5f, (float)(py0+panelH-24), 1.0f, 0.8f,0.8f,0.8f,1,1);
}

static void game_tick(float dt){
    if(g_screen != SCR_GAME || g_inv_open) return;
    if(dt > 0.05f) dt = 0.05f;
    if(g_dummy.hurt > 0){ g_dummy.hurt -= dt; if(g_dummy.hurt < 0) g_dummy.hurt = 0; }
    if(!g_dummy.alive){
        g_dummy.respawn -= dt;
        if(g_dummy.respawn <= 0){ g_dummy.alive=1; g_dummy.hp=20.0f; g_dummy.hurt=0; g_dummy.x=36.5f; g_dummy.y=5.0f; g_dummy.z=36.5f; }
    }

    /* mouse look */
    if(g_mouse_captured){
        /* use accumulated delta from WM_MOUSEMOVE */
        float mdx = (float)g_mouse_dx_accum;
        float mdy = (float)g_mouse_dy_accum;
        g_mouse_dx_accum = 0; g_mouse_dy_accum = 0;
        float sens = g_opt_sensitivity * 0.0008f;
        g_pyaw += mdx * sens;
        g_ppitch -= mdy * sens;
        if(g_ppitch > 1.55f) g_ppitch = 1.55f;
        if(g_ppitch < -1.55f) g_ppitch = -1.55f;
    }

    /* movement */
    float speed = g_keys[VK_CONTROL] ? 5.6f : 4.3f; /* sprint/normal (blocks/sec approx) */
    if(g_game_mode==1) speed = 8.0f;
    float wishx=0, wishz=0;
    float cyaw = cosf(g_pyaw), syaw = sinf(g_pyaw);
    float fx = syaw, fz = -cyaw; /* forward */
    float rx = cyaw, rz = syaw;  /* right */
    if(g_keys['W']) { wishx += fx; wishz += fz; }
    if(g_keys['S']) { wishx -= fx; wishz -= fz; }
    if(g_keys['D']) { wishx += rx; wishz += rz; }
    if(g_keys['A']) { wishx -= rx; wishz -= rz; }
    float len = sqrtf(wishx*wishx + wishz*wishz);
    if(len > 0.001f){ wishx = wishx/len*speed; wishz = wishz/len*speed; }

    /* gravity / jump (Minecraft-like) */
    float gravity = -28.0f; /* blocks/s^2 */
    if(g_game_mode==1){
        if(g_keys[VK_SPACE]) g_pvy = 6.0f;
        else if(g_keys[VK_SHIFT]) g_pvy = -6.0f;
        else g_pvy = 0.0f;
        g_p_on_ground = 0;
    } else {
        if(g_p_on_ground && g_keys[VK_SPACE]){
            g_pvy = 9.0f; /* jump */
            g_p_on_ground = 0;
        }
        g_pvy += gravity * dt;
        if(g_pvy < -50.0f) g_pvy = -50.0f;
    }

    float dx = wishx * dt;
    float dy = g_pvy * dt;
    float dz = wishz * dt;

    g_p_on_ground = 0;
    player_move_axis(dx, dy, dz);

    /* fall out of world */
    if(g_py < -20.0f){ game_reset_player(); g_p_health -= 4; if(g_p_health < 0) g_p_health = 0; }
}

static int game_raycast(float maxd, int *outx,int *outy,int *outz,int *outnx,int *outny,int *outnz){
    /* simple DDA voxel raycast */
    float ox=g_px, oy=g_py+1.62f, oz=g_pz;
    float dx=sinf(g_pyaw)*cosf(g_ppitch);
    float dy=sinf(g_ppitch);
    float dz=-cosf(g_pyaw)*cosf(g_ppitch);
    float len=sqrtf(dx*dx+dy*dy+dz*dz); if(len<0.0001f) return 0; dx/=len;dy/=len;dz/=len;
    int x=(int)floorf(ox), y=(int)floorf(oy), z=(int)floorf(oz);
    int stepX = dx>0?1:-1, stepY=dy>0?1:-1, stepZ=dz>0?1:-1;
    float tDeltaX = dx==0?1e30f:fabsf(1.0f/dx);
    float tDeltaY = dy==0?1e30f:fabsf(1.0f/dy);
    float tDeltaZ = dz==0?1e30f:fabsf(1.0f/dz);
    float tMaxX = dx==0?1e30f:((dx>0?(x+1-ox):(ox-x)) * tDeltaX);
    float tMaxY = dy==0?1e30f:((dy>0?(y+1-oy):(oy-y)) * tDeltaY);
    float tMaxZ = dz==0?1e30f:((dz>0?(z+1-oz):(oz-z)) * tDeltaZ);
    int nx=0,ny=0,nz=0;
    float t=0;
    for(int i=0;i<256;i++){
        if(is_solid_block(world_get(x,y,z))){
            *outx=x;*outy=y;*outz=z;*outnx=nx;*outny=ny;*outnz=nz; return 1;
        }
        if(tMaxX < tMaxY){
            if(tMaxX < tMaxZ){ t=tMaxX; tMaxX+=tDeltaX; x+=stepX; nx=-stepX;ny=0;nz=0; }
            else { t=tMaxZ; tMaxZ+=tDeltaZ; z+=stepZ; nx=0;ny=0;nz=-stepZ; }
        } else {
            if(tMaxY < tMaxZ){ t=tMaxY; tMaxY+=tDeltaY; y+=stepY; nx=0;ny=-stepY;nz=0; }
            else { t=tMaxZ; tMaxZ+=tDeltaZ; z+=stepZ; nx=0;ny=0;nz=-stepZ; }
        }
        if(t > maxd) break;
    }
    return 0;
}

static void game_attack_or_break(void){
    if(g_inv_open) return;
    /* check dummy hit first */
    if(g_dummy.alive){
        float ox=g_px, oy=g_py+1.62f, oz=g_pz;
        float dx=sinf(g_pyaw)*cosf(g_ppitch);
        float dy=sinf(g_ppitch);
        float dz=-cosf(g_pyaw)*cosf(g_ppitch);
        float len=sqrtf(dx*dx+dy*dy+dz*dz); if(len>0.0001f){ dx/=len;dy/=len;dz/=len; }
        /* ray vs dummy AABB */
        float minx=g_dummy.x-0.35f, maxx=g_dummy.x+0.35f;
        float miny=g_dummy.y, maxy=g_dummy.y+1.85f;
        float minz=g_dummy.z-0.35f, maxz=g_dummy.z+0.35f;
        float tmin=0.0f, tmax=6.0f;
        int hit=1;
        float t1,t2;
        if(fabsf(dx)<0.0001f){ if(ox<minx||ox>maxx) hit=0; } else { t1=(minx-ox)/dx; t2=(maxx-ox)/dx; if(t1>t2){float tmp=t1;t1=t2;t2=tmp;} if(t1>tmin)tmin=t1; if(t2<tmax)tmax=t2; if(tmin>tmax) hit=0; }
        if(fabsf(dy)<0.0001f){ if(oy<miny||oy>maxy) hit=0; } else { t1=(miny-oy)/dy; t2=(maxy-oy)/dy; if(t1>t2){float tmp=t1;t1=t2;t2=tmp;} if(t1>tmin)tmin=t1; if(t2<tmax)tmax=t2; if(tmin>tmax) hit=0; }
        if(fabsf(dz)<0.0001f){ if(oz<minz||oz>maxz) hit=0; } else { t1=(minz-oz)/dz; t2=(maxz-oz)/dz; if(t1>t2){float tmp=t1;t1=t2;t2=tmp;} if(t1>tmin)tmin=t1; if(t2<tmax)tmax=t2; if(tmin>tmax) hit=0; }
        if(hit && tmax>=0 && tmin <= 5.0f){
            ItemDef *it=&g_hotbar[g_hotbar_sel];
            float dmg = it->is_weapon ? it->damage : 1.0f;
            g_dummy.hp -= dmg;
            g_dummy.hurt = 0.25f;
            play_click();
            if(g_dummy.hp <= 0){ g_dummy.alive=0; g_dummy.respawn=3.0f; }
            return;
        }
    }
    /* break block */
    int bx,by,bz,nx,ny,nz;
    if(game_raycast(5.0f,&bx,&by,&bz,&nx,&ny,&nz)){
        unsigned char b = world_get(bx,by,bz);
        if(b!=7){ /* don't break bedrock */
            world_set(bx,by,bz,0);
            play_click();
        }
    }
}

static void game_place_block(void){
    if(g_inv_open) return;
    ItemDef *it=&g_hotbar[g_hotbar_sel];
    if(it->block_id <= 0) return;
    int bx,by,bz,nx,ny,nz;
    if(game_raycast(5.0f,&bx,&by,&bz,&nx,&ny,&nz)){
        int px2=bx+nx, py2=by+ny, pz2=bz+nz;
        /* don't place inside player */
        if(!(px2 >= (int)floorf(g_px-0.3f) && px2 <= (int)floorf(g_px+0.3f) && py2 >= (int)floorf(g_py) && py2 <= (int)floorf(g_py+1.8f) && pz2 >= (int)floorf(g_pz-0.3f) && pz2 <= (int)floorf(g_pz+0.3f))){
            world_set(px2,py2,pz2,(unsigned char)it->block_id);
            play_click();
        }
    }
}

static void layout_pause(void){
    ui_clear();
    int w=g_gui_w,h=g_gui_h;
    ui_add_btn((float)(w/2 - 100), (float)(h/2 - 48), 200, 20, "Back to Game", 1);
    ui_add_btn((float)(w/2 - 100), (float)(h/2 - 24), 200, 20, "Options...", 1);
    ui_add_btn((float)(w/2 - 100), (float)(h/2 + 0), 200, 20, "Quit to Title", 1);
}
static void layout_title(void){
    ui_clear();
    int w = g_gui_w, h = g_gui_h;
    int topPos = h/4 + 48;
    /* Singleplayer */
    ui_add_btn((float)(w/2 - 100), (float)topPos, 200, 20, "Singleplayer", 1);
    /* Multiplayer */
    int topPos2 = topPos + 24;
    ui_add_btn((float)(w/2 - 100), (float)topPos2, 200, 20, "Multiplayer", 1);
    /* Realms */
    int topPos3 = topPos2 + 24;
    ui_add_btn((float)(w/2 - 100), (float)topPos3, 200, 20, "Minecraft Realms", 1);

    int rowY = topPos3 + 24 + 12; /* after gap */
    /* 3 small icon buttons centered: language, options-side? match MC: friends, language, accessibility */
    /* We'll place language and accessibility as small 20x20 */
    int smallW=20;
    int total = 2*smallW + 4;
    int sx = w/2 - total/2;
    ui_add_btn((float)sx, (float)rowY, 20, 20, "L", 1); /* language */
    ui_add_btn((float)(sx+24), (float)rowY, 20, 20, "A", 1); /* accessibility */

    /* Options / Quit row */
    int optY = rowY + 24;
    ui_add_btn((float)(w/2 - 100), (float)optY, 98, 20, "Options...", 1);
    ui_add_btn((float)(w/2 + 2), (float)optY, 98, 20, "Quit Game", 1);
}

static void layout_singleplayer(void){
    ui_clear();
    int w=g_gui_w,h=g_gui_h;
    /* title */
    /* world list area placeholder */
    /* buttons bottom: Select World, Create New World, Edit, Delete, Re-Create, Back */
    int y = h - 52;
    ui_add_btn((float)(w/2 - 154), (float)y, 150, 20, "Play Selected World", 0); /* disabled, no selection */
    ui_add_btn((float)(w/2 + 4),   (float)y, 150, 20, "Create New World", 1);
    y += 24;
    ui_add_btn((float)(w/2 - 154), (float)y, 72, 20, "Edit", 0);
    ui_add_btn((float)(w/2 - 76),  (float)y, 72, 20, "Delete", 0);
    ui_add_btn((float)(w/2 + 4),   (float)y, 72, 20, "Re-Create", 0);
    ui_add_btn((float)(w/2 + 82),  (float)y, 72, 20, "Back", 1);
}

static void layout_create_world(void){
    ui_clear();
    int w=g_gui_w,h=g_gui_h;
    int cx = w/2 - 100;
    int y = h/4 - 16;
    ui_add_input((float)cx, (float)(y+12), 200, 20, "World Name", g_world_name, 120);
    y += 52;
    ui_add_toggle((float)cx, (float)y, 200, 20, "Game Mode", 3, "Survival","Creative","Hardcore","", g_world_gamemode);
    y += 24;
    ui_add_toggle((float)cx, (float)y, 200, 20, "Difficulty", 4, "Peaceful","Easy","Normal","Hard", g_world_difficulty);
    y += 36;
    ui_add_btn((float)cx, (float)y, 200, 20, "More World Options...", 1);
    y += 48;
    ui_add_btn((float)(w/2 - 155), (float)(h-28), 150, 20, "Create New World", 1);
    ui_add_btn((float)(w/2 + 5),   (float)(h-28), 150, 20, "Cancel", 1);
}

static void layout_multiplayer(void){
    ui_clear();
    int w=g_gui_w,h=g_gui_h;
    int y = h - 52;
    ui_add_btn((float)(w/2 - 154), (float)y, 150, 20, "Join Server", 0);
    ui_add_btn((float)(w/2 + 4),   (float)y, 150, 20, "Direct Connection", 1);
    y += 24;
    ui_add_btn((float)(w/2 - 154), (float)y, 72, 20, "Add Server", 1);
    ui_add_btn((float)(w/2 - 76),  (float)y, 72, 20, "Refresh", 1);
    ui_add_btn((float)(w/2 + 4),   (float)y, 72, 20, "Delete", 0);
    ui_add_btn((float)(w/2 + 82),  (float)y, 72, 20, "Back", 1);
}

static void layout_add_server(void){
    ui_clear();
    int w=g_gui_w,h=g_gui_h;
    int cx = w/2 - 100;
    ui_add_input((float)cx, (float)(h/2 - 40), 200, 20, "Server Name", g_server_name, 120);
    ui_add_input((float)cx, (float)(h/2 + 10), 200, 20, "Server Address", g_server_addr, 120);
    ui_add_btn((float)(w/2 - 100), (float)(h/2 + 50), 98, 20, "Done", 1);
    ui_add_btn((float)(w/2 + 2), (float)(h/2 + 50), 98, 20, "Cancel", 1);
}
static void layout_direct_connect(void){
    ui_clear();
    int w=g_gui_w,h=g_gui_h;
    int cx = w/2 - 100;
    ui_add_input((float)cx, (float)(h/2 - 10), 200, 20, "Server Address", g_server_addr, 120);
    ui_add_btn((float)(w/2 - 100), (float)(h/2 + 30), 98, 20, "Join Server", 1);
    ui_add_btn((float)(w/2 + 2), (float)(h/2 + 30), 98, 20, "Cancel", 1);
}

static void layout_options(void){
    ui_clear();
    int w=g_gui_w,h=g_gui_h;
    int left = w/2 - 155;
    int right = w/2 + 5;
    int y = h/6 - 12;
    /* FOV slider top row like MC */
    ui_add_slider((float)left, (float)y, 150, 20, "FOV", 30, 110, g_opt_fov, "fov");
    ui_add_btn((float)right, (float)y, 150, 20, "Online...", 1);
    y += 24;
    ui_add_btn((float)left, (float)y, 150, 20, "Skin Customization...", 1);
    ui_add_btn((float)right,(float)y, 150, 20, "Music & Sounds...", 1);
    y += 24;
    ui_add_btn((float)left, (float)y, 150, 20, "Video Settings...", 1);
    ui_add_btn((float)right,(float)y, 150, 20, "Controls...", 1);
    y += 24;
    ui_add_btn((float)left, (float)y, 150, 20, "Language...", 1);
    ui_add_btn((float)right,(float)y, 150, 20, "Chat Settings...", 1);
    y += 24;
    ui_add_btn((float)left, (float)y, 150, 20, "Resource Packs...", 1);
    ui_add_btn((float)right,(float)y, 150, 20, "Accessibility Settings...", 1);
    y += 24;
    ui_add_btn((float)left, (float)y, 150, 20, "Telemetry...", 0); /* disabled like MC when not available */
    ui_add_btn((float)right,(float)y, 150, 20, "Credits & Attribution...", 1);
    y += 36;
    ui_add_btn((float)(w/2 - 100), (float)y, 200, 20, "Done", 1);
}

static void layout_sound_options(void){
    ui_clear();
    int w=g_gui_w,h=g_gui_h;
    int left = w/2 - 155;
    int right = w/2 + 5;
    int y = h/6;
    ui_add_slider((float)left, (float)y, 150, 20, "Master Volume", 0, 100, g_opt_master_vol, "pct"); y+=24;
    ui_add_slider((float)left, (float)y, 150, 20, "Music", 0, 100, g_opt_music_vol, "pct");
    ui_add_slider((float)right,(float)(y-24), 150, 20, "Hostile Creatures", 0, 100, g_opt_hostile_vol, "pct");
    ui_add_slider((float)right,(float)y, 150, 20, "Friendly Creatures", 0, 100, g_opt_players_vol, "pct"); y+=24;
    ui_add_slider((float)left, (float)y, 150, 20, "Blocks", 0, 100, g_opt_blocks_vol, "pct");
    ui_add_slider((float)right,(float)y, 150, 20, "Players", 0, 100, g_opt_ui_vol, "pct"); y+=24;
    ui_add_btn((float)(w/2 - 100), (float)(h/6 + 168), 200, 20, "Done", 1);
}

static void layout_video_settings(void){
    ui_clear();
    int w=g_gui_w,h=g_gui_h;
    int left = w/2 - 155;
    int right = w/2 + 5;
    int y = h/6;
    ui_add_toggle((float)left, (float)y, 150, 20, "GUI Scale", 4, "Auto","Small","Normal","Large", g_opt_gui_scale);
    ui_add_slider((float)right,(float)y, 150, 20, "Max Framerate", 10, 260, g_opt_framerate, "int"); y+=24;
    ui_add_toggle((float)left, (float)y, 150, 20, "VSync", 2, "OFF","ON","","", g_opt_vsync);
    ui_add_slider((float)right,(float)y, 150, 20, "Render Distance", 2, 32, g_opt_render_distance, "chunks"); y+=24;
    ui_add_btn((float)(w/2 - 100), (float)(h/6 + 168), 200, 20, "Done", 1);
}

static const char *g_keybind_names[] = {
    "Move Forward","Move Left","Move Back","Move Right","Jump","Sneak","Sprint","Inventory","Drop Item","Chat"
};
static int g_keybind_keys[] = { 'W','A','S','D', VK_SPACE, VK_SHIFT, VK_CONTROL, 'E','Q','T' };
static const int g_keybind_count = 10;

static void layout_controls(void){
    ui_clear();
    int w=g_gui_w,h=g_gui_h;
    int y = h/6 - 12;
    ui_add_slider((float)(w/2 - 155), (float)y, 310, 20, "Mouse Sensitivity", 0, 200, g_opt_sensitivity, "pct");
    y += 36;
    for(int i=0;i<g_keybind_count;i++){
        int row = i/2;
        int col = i%2;
        int bx = (col==0) ? (w/2 - 155) : (w/2 + 5);
        int by = y + row*24;
        char label[96];
        const char *kname = "Key";
        char kbuf[32];
        if(g_rebind_index==i) { kname = "> Press key <"; }
        else {
            int k=g_keybind_keys[i];
            if(k==VK_SPACE) kname="Space";
            else if(k==VK_SHIFT) kname="Shift";
            else if(k==VK_CONTROL) kname="Ctrl";
            else { kbuf[0]=(char)k; kbuf[1]=0; kname=kbuf; }
        }
        _snprintf(label,sizeof(label), "%s: %s", g_keybind_names[i], kname);
        ui_add_btn((float)bx,(float)by,150,20,label,1);
    }
    ui_add_btn((float)(w/2 - 100), (float)(h/6 + 180), 200, 20, "Done", 1);
}

static void layout_language(void){
    ui_clear();
    int w=g_gui_w,h=g_gui_h;
    draw_text_centered("Language", (float)w/2, (float)(h/6 - 12), 1.0f, 1,1,1,1, 1);
    ui_add_btn((float)(w/2 - 100), (float)(h/2 - 10), 200, 20, "English (US) [Selected]", 1);
    ui_add_btn((float)(w/2 - 100), (float)(h - 38), 200, 20, "Done", 1);
}

static void layout_accessibility(void){
    ui_clear();
    int w=g_gui_w,h=g_gui_h;
    int y=h/6;
    ui_add_toggle((float)(w/2 - 155),(float)y,150,20,"Narrator",2,"OFF","ON","","",0);
    ui_add_toggle((float)(w/2 + 5),(float)y,150,20,"Show Subtitles",2,"OFF","ON","","",0); y+=24;
    ui_add_toggle((float)(w/2 - 155),(float)y,150,20,"High Contrast",2,"OFF","ON","","",0);
    ui_add_toggle((float)(w/2 + 5),(float)y,150,20,"Auto-Jump",2,"OFF","ON","","",0); y+=24;
    ui_add_toggle((float)(w/2 - 155),(float)y,150,20,"Text Background",2,"OFF","ON","","",1);
    ui_add_btn((float)(w/2 - 100), (float)(h - 38), 200, 20, "Done", 1);
}

static void layout_skin(void){
    ui_clear();
    int w=g_gui_w,h=g_gui_h;
    int y=h/6;
    ui_add_toggle((float)(w/2 - 155),(float)y,150,20,"Cape",2,"OFF","ON","","",1);
    ui_add_toggle((float)(w/2 + 5),(float)y,150,20,"Jacket",2,"OFF","ON","","",1); y+=24;
    ui_add_toggle((float)(w/2 - 155),(float)y,150,20,"Left Sleeve",2,"OFF","ON","","",1);
    ui_add_toggle((float)(w/2 + 5),(float)y,150,20,"Right Sleeve",2,"OFF","ON","","",1); y+=24;
    ui_add_toggle((float)(w/2 - 155),(float)y,150,20,"Left Pants Leg",2,"OFF","ON","","",1);
    ui_add_toggle((float)(w/2 + 5),(float)y,150,20,"Right Pants Leg",2,"OFF","ON","","",1); y+=24;
    ui_add_toggle((float)(w/2 - 155),(float)y,150,20,"Hat",2,"OFF","ON","","",1);
    ui_add_btn((float)(w/2 - 100), (float)(h - 38), 200, 20, "Done", 1);
}

static void layout_credits(void){
    ui_clear();
    int w=g_gui_w,h=g_gui_h;
    ui_add_btn((float)(w/2 - 100), (float)(h - 38), 200, 20, "Done", 1);
}

static void ui_build_screen(void){
    switch(g_screen){
        case SCR_TITLE: layout_title(); break;
        case SCR_SINGLEPLAYER: layout_singleplayer(); break;
        case SCR_CREATE_WORLD: layout_create_world(); break;
        case SCR_MULTIPLAYER: layout_multiplayer(); break;
        case SCR_ADD_SERVER: layout_add_server(); break;
        case SCR_DIRECT_CONNECT: layout_direct_connect(); break;
        case SCR_OPTIONS: layout_options(); break;
        case SCR_SOUND_OPTIONS: layout_sound_options(); break;
        case SCR_VIDEO_SETTINGS: layout_video_settings(); break;
        case SCR_CONTROLS: layout_controls(); break;
        case SCR_LANGUAGE: layout_language(); break;
        case SCR_ACCESSIBILITY: layout_accessibility(); break;
        case SCR_SKIN: layout_skin(); break;
        case SCR_CREDITS: layout_credits(); break;
        case SCR_PAUSE: layout_pause(); break;
        default: ui_clear(); break;
    }
}

static void ui_go(ScreenId s){ g_prev_screen = g_screen; g_screen = s; g_modal_open=0; ui_build_screen(); }

static void on_button_click(const char *label){
    play_click();
    if(g_modal_open){ g_modal_open=0; return; }

    /* Title */
    if(g_screen==SCR_TITLE){
        if(strcmp(label,"Singleplayer")==0){ ui_go(SCR_SINGLEPLAYER); return; }
        if(strcmp(label,"Multiplayer")==0){ ui_go(SCR_MULTIPLAYER); return; }
        if(strcmp(label,"Minecraft Realms")==0){ open_modal("Minecraft Realms is not available in MCBlood (clean-room build)."); return; }
        if(strcmp(label,"Options...")==0){ ui_go(SCR_OPTIONS); return; }
        if(strcmp(label,"Quit Game")==0){ g_should_close=1; return; }
        if(strcmp(label,"L")==0){ ui_go(SCR_LANGUAGE); return; }
        if(strcmp(label,"A")==0){ ui_go(SCR_ACCESSIBILITY); return; }
    }

    /* Singleplayer */
    if(g_screen==SCR_SINGLEPLAYER){
        if(strcmp(label,"Create New World")==0){ ui_go(SCR_CREATE_WORLD); return; }
        if(strcmp(label,"Play Selected World")==0){ game_enter(); return; }
        if(strcmp(label,"Back")==0){ ui_go(SCR_TITLE); return; }
        if(strcmp(label,"Edit")==0 || strcmp(label,"Delete")==0 || strcmp(label,"Re-Create")==0){ open_modal("No world selected."); return; }
    }

    /* Create World */
    if(g_screen==SCR_CREATE_WORLD){
        if(strcmp(label,"More World Options...")==0){ open_modal("More World Options coming in worldgen milestone."); return; }
        if(strcmp(label,"Create New World")==0){ game_enter(); return; }
        if(strcmp(label,"Cancel")==0){ ui_go(SCR_SINGLEPLAYER); return; }
    }

    /* Multiplayer */
    if(g_screen==SCR_MULTIPLAYER){
        if(strcmp(label,"Direct Connection")==0){ ui_go(SCR_DIRECT_CONNECT); return; }
        if(strcmp(label,"Add Server")==0){ ui_go(SCR_ADD_SERVER); return; }
        if(strcmp(label,"Refresh")==0){ open_modal("No servers found. (Multiplayer networking comes in a later milestone)"); return; }
        if(strcmp(label,"Join Server")==0){ open_modal("No server selected."); return; }
        if(strcmp(label,"Delete")==0){ open_modal("No server selected."); return; }
        if(strcmp(label,"Back")==0){ ui_go(SCR_TITLE); return; }
    }

    if(g_screen==SCR_ADD_SERVER){
        if(strcmp(label,"Done")==0){ open_modal("Server saved (local UI demo). Networking milestone comes next."); return; }
        if(strcmp(label,"Cancel")==0){ ui_go(SCR_MULTIPLAYER); return; }
    }
    if(g_screen==SCR_DIRECT_CONNECT){
        if(strcmp(label,"Join Server")==0){ open_modal("Networking milestone coming next. UI parity is active."); return; }
        if(strcmp(label,"Cancel")==0){ ui_go(SCR_MULTIPLAYER); return; }
    }

    /* Options */
    if(g_screen==SCR_OPTIONS){
        if(strcmp(label,"Online...")==0){ open_modal("Online options unavailable in clean-room build."); return; }
        if(strcmp(label,"Skin Customization...")==0){ ui_go(SCR_SKIN); return; }
        if(strcmp(label,"Music & Sounds...")==0){ ui_go(SCR_SOUND_OPTIONS); return; }
        if(strcmp(label,"Video Settings...")==0){ ui_go(SCR_VIDEO_SETTINGS); return; }
        if(strcmp(label,"Controls...")==0){ ui_go(SCR_CONTROLS); return; }
        if(strcmp(label,"Language...")==0){ ui_go(SCR_LANGUAGE); return; }
        if(strcmp(label,"Chat Settings...")==0){ open_modal("Chat Settings screen coming in a later milestone."); return; }
        if(strcmp(label,"Resource Packs...")==0){ open_modal("Resource Packs screen coming in a later milestone."); return; }
        if(strcmp(label,"Accessibility Settings...")==0){ ui_go(SCR_ACCESSIBILITY); return; }
        if(strcmp(label,"Credits & Attribution...")==0){ ui_go(SCR_CREDITS); return; }
        if(strcmp(label,"Done")==0){ if(g_return_to_pause){ g_screen=SCR_PAUSE; ui_build_screen(); } else { ui_go(SCR_TITLE); } return; }
    }

    if(g_screen==SCR_SOUND_OPTIONS){ if(strcmp(label,"Done")==0){ ui_go(SCR_OPTIONS); return; } }
    if(g_screen==SCR_VIDEO_SETTINGS){ if(strcmp(label,"Done")==0){ ui_go(SCR_OPTIONS); return; } }
    if(g_screen==SCR_LANGUAGE){ if(strcmp(label,"Done")==0){ ui_go(SCR_OPTIONS); return; } if(strstr(label,"English")){ open_modal("Language: English (US)"); return; } }
    if(g_screen==SCR_ACCESSIBILITY){ if(strcmp(label,"Done")==0){ ui_go(SCR_OPTIONS); return; } }
    if(g_screen==SCR_SKIN){ if(strcmp(label,"Done")==0){ ui_go(SCR_OPTIONS); return; } }
    if(g_screen==SCR_CREDITS){ if(strcmp(label,"Done")==0){ ui_go(SCR_OPTIONS); return; } }
    if(g_screen==SCR_CONTROLS){
        if(strcmp(label,"Done")==0){ ui_go(SCR_OPTIONS); return; }
        /* keybind buttons */
        for(int i=0;i<g_keybind_count;i++){
            if(strncmp(label, g_keybind_names[i], strlen(g_keybind_names[i]))==0){
                g_rebind_index = i;
                ui_build_screen();
                return;
            }
        }
    }

    /* Pause */
    if(g_screen==SCR_PAUSE){
        if(strcmp(label,"Back to Game")==0){ g_mouse_captured=1; ShowCursor(FALSE); g_screen=SCR_GAME; return; }
        if(strcmp(label,"Options...")==0){ g_return_to_pause=1; ui_go(SCR_OPTIONS); return; }
        if(strcmp(label,"Quit to Title")==0){ g_return_to_pause=0; g_mouse_captured=0; ShowCursor(TRUE); ui_go(SCR_TITLE); return; }
    }
}

static void ui_update(void){
    ui_build_screen(); /* rebuild for responsive layout */
    float mx=(float)gui_mouse_x(), my=(float)gui_mouse_y();
    /* update hover */
    for(int i=0;i<g_btn_count;i++) g_btns[i].hovered = point_in(mx,my,g_btns[i].x,g_btns[i].y,g_btns[i].w,g_btns[i].h);
    for(int i=0;i<g_slider_count;i++) g_sliders[i].hovered = point_in(mx,my,g_sliders[i].x,g_sliders[i].y,g_sliders[i].w,g_sliders[i].h);
    /* slider dragging */
    if(g_mouse_down){
        for(int i=0;i<g_slider_count;i++){
            UiSlider *s=&g_sliders[i];
            if(s->dragging || (g_mouse_clicked && s->hovered)){
                s->dragging = 1;
                float t = (mx - s->x) / (s->w - 8.0f);
                if(t<0) t=0; if(t>1) t=1;
                s->value = s->vmin + t*(s->vmax - s->vmin);
                /* apply */
                if(strcmp(s->label,"FOV")==0) g_opt_fov=s->value;
                else if(strcmp(s->label,"Master Volume")==0) g_opt_master_vol=s->value;
                else if(strcmp(s->label,"Music")==0) g_opt_music_vol=s->value;
                else if(strcmp(s->label,"Blocks")==0) g_opt_blocks_vol=s->value;
                else if(strcmp(s->label,"Hostile Creatures")==0) g_opt_hostile_vol=s->value;
                else if(strcmp(s->label,"Friendly Creatures")==0) g_opt_players_vol=s->value;
                else if(strcmp(s->label,"Players")==0) g_opt_ui_vol=s->value;
                else if(strcmp(s->label,"Max Framerate")==0) g_opt_framerate=s->value;
                else if(strcmp(s->label,"Render Distance")==0) g_opt_render_distance=s->value;
                else if(strcmp(s->label,"Mouse Sensitivity")==0) g_opt_sensitivity=s->value;
            }
        }
    } else {
        for(int i=0;i<g_slider_count;i++) g_sliders[i].dragging=0;
    }

    /* keybind capture */
    if(g_rebind_index >= 0){
        for(int k=8;k<256;k++){
            if(g_keys[k] && k!=VK_ESCAPE){
                g_keybind_keys[g_rebind_index] = k;
                g_rebind_index = -1;
                play_click();
                ui_build_screen();
                break;
            }
        }
        if(g_keys[VK_ESCAPE]){ g_rebind_index=-1; g_keys[VK_ESCAPE]=0; }
    }

    /* text input focus + typing */
    if(g_mouse_clicked){
        for(int i=0;i<g_input_count;i++){
            UiTextInput *in=&g_inputs[i];
            in->focused = point_in(mx,my,in->x,in->y,in->w,in->h);
        }
    }
    /* typed chars */
    for(int i=0;i<g_input_count;i++){
        UiTextInput *in=&g_inputs[i];
        if(!in->focused) continue;
        for(int c=0;c<g_char_count;c++){
            int ch=g_char_buf[c];
            int len=(int)strlen(in->value);
            if(ch>=32 && ch<127 && len < in->maxlen-1){ in->value[len]=(char)ch; in->value[len+1]=0; }
        }
        if(g_backspace){
            int len=(int)strlen(in->value);
            if(len>0) in->value[len-1]=0;
        }
        /* sync back */
        if(g_screen==SCR_CREATE_WORLD) strncpy(g_world_name, in->value, sizeof(g_world_name)-1);
        if(g_screen==SCR_ADD_SERVER || g_screen==SCR_DIRECT_CONNECT){
            if(i==0 && g_screen==SCR_ADD_SERVER) strncpy(g_server_name, in->value, sizeof(g_server_name)-1);
            if((i==1 && g_screen==SCR_ADD_SERVER) || (i==0 && g_screen==SCR_DIRECT_CONNECT)) strncpy(g_server_addr, in->value, sizeof(g_server_addr)-1);
        }
    }
    g_char_count=0; g_char_buf[0]=0; g_backspace=0;

    /* clicks */
    if(g_mouse_clicked){
        g_mouse_clicked = 0;
        if(g_modal_open){
            play_click();
            g_modal_open = 0;
        } else {
            /* toggles */
            int toggled=0;
            for(int i=0;i<g_toggle_count;i++){
                UiToggle *t=&g_toggles[i];
                if(point_in(mx,my,t->x,t->y,t->w,t->h)){
                    t->value = (t->value + 1) % (t->opt_count>0?t->opt_count:1);
                    play_click();
                    /* apply toggles */
                    if(strcmp(t->label,"Game Mode")==0) g_world_gamemode=t->value;
                    else if(strcmp(t->label,"Difficulty")==0) g_world_difficulty=t->value;
                    else if(strcmp(t->label,"GUI Scale")==0) g_opt_gui_scale=t->value;
                    else if(strcmp(t->label,"VSync")==0) g_opt_vsync=t->value;
                    toggled=1; break;
                }
            }
            if(!toggled){
                for(int i=0;i<g_btn_count;i++){
                    UiBtn *b=&g_btns[i];
                    if(b->enabled && point_in(mx,my,b->x,b->y,b->w,b->h)){
                        on_button_click(b->label);
                        break;
                    }
                }
            }
        }
    }

    /* ESC handling */
    static int esc_was=0;
    if(g_keys[VK_ESCAPE] && !esc_was){
        if(g_modal_open) { g_modal_open=0; play_click(); }
        else if(g_screen==SCR_TITLE) { /* do nothing like MC */ }
        else if(g_screen==SCR_CREATE_WORLD) { play_click(); ui_go(SCR_SINGLEPLAYER); }
        else if(g_screen==SCR_ADD_SERVER || g_screen==SCR_DIRECT_CONNECT) { play_click(); ui_go(SCR_MULTIPLAYER); }
        else if(g_screen==SCR_OPTIONS || g_screen==SCR_CREDITS) { play_click(); if(g_return_to_pause){ g_screen=SCR_PAUSE; ui_build_screen(); } else { ui_go(SCR_TITLE); } }
        else if(g_screen==SCR_SOUND_OPTIONS || g_screen==SCR_VIDEO_SETTINGS || g_screen==SCR_CONTROLS || g_screen==SCR_LANGUAGE || g_screen==SCR_ACCESSIBILITY || g_screen==SCR_SKIN) { play_click(); ui_go(SCR_OPTIONS); }
        else if(g_screen==SCR_PAUSE) { play_click(); g_mouse_captured=1; ShowCursor(FALSE); g_screen=SCR_GAME; }
        else { play_click(); ui_go(SCR_TITLE); }
    }
    esc_was = g_keys[VK_ESCAPE];
}

static void draw_tiled(Tex *t, float x, float y, float w, float h, float tileW, float tileH, float alpha){
    if(!t || !t->srv){ draw_rect(x,y,w,h,0.1f,0.1f,0.1f,alpha); return; }
    /* tile texture across area */
    for(float yy=y; yy<y+h; yy+=tileH){
        for(float xx=x; xx<x+w; xx+=tileW){
            float dw = tileW; float dh = tileH;
            if(xx+dw > x+w) dw = (x+w)-xx;
            if(yy+dh > y+h) dh = (y+h)-yy;
            float u1 = dw/tileW;
            float v1 = dh/tileH;
            draw_tex(t, xx,yy,dw,dh, 0,0,u1,v1, 1,1,1,alpha, 1);
        }
    }
}

static void draw_dirt_bg(void){
    if(g_options_bg_ok && g_tex_options_bg.srv){
        /* MC options background is dirt tiled with darkening */
        draw_tiled(&g_tex_options_bg, 0,0,(float)g_gui_w,(float)g_gui_h, 32,32, 1.0f);
        /* darken */
        draw_rect(0,0,(float)g_gui_w,(float)g_gui_h, 0,0,0,0.5f);
    } else if(g_menu_bg_ok && g_tex_menu_bg.srv){
        draw_tiled(&g_tex_menu_bg, 0,0,(float)g_gui_w,(float)g_gui_h, 32,32, 1.0f);
        draw_rect(0,0,(float)g_gui_w,(float)g_gui_h, 0,0,0,0.5f);
    } else {
        /* fallback dirt-ish */
        draw_rect(0,0,(float)g_gui_w,(float)g_gui_h, 0.12f,0.08f,0.06f,1.0f);
        for(int y=0;y<g_gui_h;y+=16){
            for(int x=0;x<g_gui_w;x+=16){
                float v = ((x*37+y*13)%20)/200.0f;
                draw_rect((float)x,(float)y,16,16, 0.1f+v,0.07f+v,0.05f+v,1);
            }
        }
        draw_rect(0,0,(float)g_gui_w,(float)g_gui_h, 0,0,0,0.45f);
    }
}

static void draw_panorama_bg(float t){
    /* draw 3D panorama cube */
    int hasAll=1;
    for(int i=0;i<6;i++) if(!g_tex_panorama[i].srv) hasAll=0;
    if(hasAll){
        /* bob is subtle pitch oscillation */
        float bob = sinf(t * 0.05f) * 5.0f;
        draw_panorama(g_tex_panorama, g_panorama_spin, bob);
        /* restore 2D state after 3D panorama */
        dx_setup_2d();
    } else {
        /* fallback gradient */
        draw_rect(0,0,(float)g_gui_w,(float)g_gui_h*0.6f, 0.35f,0.55f,0.95f,1);
        draw_rect(0,(float)g_gui_h*0.6f,(float)g_gui_w,(float)g_gui_h*0.4f, 0.2f,0.3f,0.2f,1);
    }
    /* overlay tiled 16x128 like MC (stretched to screen) */
    if(g_overlay_ok && g_tex_overlay.srv){
        /* PanoramaRenderer: blit overlay across full width/height with texture size 16x128 */
        /* it tiles by drawing the whole screen with UVs spanning? Actually blit with given width/height and textureW/H 
           means it tiles/repeats. Simpler: draw it stretched as a full-screen overlay tile pattern. */
        /* MC does: graphics.blit(TEXTURED, PANORAMA_OVERLAY, 0,0, 0.0F,0.0F, width, height, 16, 128, 16, 128); */
        /* In MC blit params: (texture, x,y,uOffset,vOffset,drawW,drawH,texW,texH,atlasW,atlasH) - draws tiled/scaled */
        /* Approximate: tile 16x128 across the screen */
        draw_tiled(&g_tex_overlay, 0,0,(float)g_gui_w,(float)g_gui_h, 16, 128, 0.65f);
    } else {
        draw_rect(0,0,(float)g_gui_w,(float)g_gui_h, 0,0,0,0.25f);
    }
}

static void draw_modal(void){
    if(!g_modal_open) return;
    draw_rect(0,0,(float)g_gui_w,(float)g_gui_h, 0,0,0,0.55f);
    int bw = 420, bh = 90;
    int bx = (g_gui_w - bw)/2;
    int by = (g_gui_h - bh)/2;
    draw_rect((float)bx,(float)by,(float)bw,(float)bh, 0.12f,0.12f,0.12f,0.95f);
    draw_rect((float)bx,(float)by,(float)bw,1,0.8f,0.2f,0.2f,1);
    draw_rect((float)bx,(float)by+bh-1,(float)bw,1,0.8f,0.2f,0.2f,1);
    draw_rect((float)bx,(float)by,1,(float)bh,0.8f,0.2f,0.2f,1);
    draw_rect((float)bx+bw-1,(float)by,1,(float)bh,0.8f,0.2f,0.2f,1);
    /* wrap-ish: draw text centered */
    draw_text_centered(g_modal, (float)g_gui_w/2, (float)by + 28, 1.0f, 1,1,1,1, 1);
    draw_text_centered("Click or press ESC to close", (float)g_gui_w/2, (float)by + 56, 1.0f, 0.7f,0.7f,0.7f,1, 1);
}

static void draw_screen(void){
    float t = g_time_s;
    if(g_screen == SCR_TITLE){
        draw_panorama_bg(t);
        dx_setup_2d();
        /* logo */
        draw_blood_logo((float)g_gui_w/2.0f, 30.0f, t);
        /* splash */
        draw_splash((float)g_gui_w/2.0f, 88.0f, t);
    } else {
        draw_dirt_bg();
        /* screen title */
        const char *title = "";
        switch(g_screen){
            case SCR_SINGLEPLAYER: title="Select World"; break;
            case SCR_CREATE_WORLD: title="Create New World"; break;
            case SCR_MULTIPLAYER: title="Play Multiplayer"; break;
            case SCR_ADD_SERVER: title="Add Server"; break;
            case SCR_DIRECT_CONNECT: title="Direct Connection"; break;
            case SCR_OPTIONS: title="Options"; break;
            case SCR_SOUND_OPTIONS: title="Music & Sound Options"; break;
            case SCR_VIDEO_SETTINGS: title="Video Settings"; break;
            case SCR_CONTROLS: title="Controls"; break;
            case SCR_LANGUAGE: title="Language"; break;
            case SCR_ACCESSIBILITY: title="Accessibility Settings"; break;
            case SCR_SKIN: title="Skin Customization"; break;
            case SCR_CREDITS: title="Credits & Attribution"; break;
            default: title=""; break;
        }
        if(g_screen == SCR_CREATE_WORLD)
            draw_text_centered(title, (float)g_gui_w/2, 20, 1.0f, 1,1,1,1, 1);
        else if(g_screen == SCR_SINGLEPLAYER)
            draw_text_centered(title, (float)g_gui_w/2, 20, 1.0f, 1,1,1,1, 1);
        else if(g_screen == SCR_MULTIPLAYER)
            draw_text_centered(title, (float)g_gui_w/2, 20, 1.0f, 1,1,1,1, 1);
        else if(g_screen == SCR_OPTIONS)
            draw_text_centered(title, (float)g_gui_w/2, 15, 1.0f, 1,1,1,1, 1);
        else if(g_screen == SCR_SOUND_OPTIONS || g_screen==SCR_VIDEO_SETTINGS || g_screen==SCR_CONTROLS || g_screen==SCR_ACCESSIBILITY || g_screen==SCR_SKIN || g_screen==SCR_LANGUAGE)
            draw_text_centered(title, (float)g_gui_w/2, 15, 1.0f, 1,1,1,1, 1);
        else if(g_screen == SCR_ADD_SERVER || g_screen == SCR_DIRECT_CONNECT)
            draw_text_centered(title, (float)g_gui_w/2, 20, 1.0f, 1,1,1,1, 1);
        else if(g_screen == SCR_CREDITS) {
            draw_text_centered("Minecraft: Blood Edition", (float)g_gui_w/2, 40, 2.0f, 0.8f,0.1f,0.1f,1, 1);
            draw_text_centered("A clean-room 26.4.1-feel build by Maazstudio", (float)g_gui_w/2, 80, 1.0f, 1,1,1,1, 1);
            draw_text_centered("Built in Blood 0.0.28", (float)g_gui_w/2, 100, 1.0f, 0.8f,0.8f,0.8f,1, 1);
            draw_text_centered("No Mojang code or assets committed.", (float)g_gui_w/2, 120, 1.0f, 0.8f,0.8f,0.8f,1, 1);
            draw_text_centered("Runtime assets loaded from your local 26.4.1 jar.", (float)g_gui_w/2, 140, 1.0f, 0.8f,0.8f,0.8f,1, 1);
            draw_text_centered("Minecraft is a trademark of Mojang Studios.", (float)g_gui_w/2, 170, 1.0f, 0.6f,0.6f,0.6f,1, 1);
        }

        /* screen-specific decorations */
        if(g_screen==SCR_SINGLEPLAYER){
            /* empty world list panel */
            draw_rect((float)g_gui_w/2 - 160, 40, 320, (float)g_gui_h - 110, 0,0,0,0.35f);
            draw_text_centered("No worlds yet (worldgen milestone coming next)", (float)g_gui_w/2, (float)g_gui_h/2 - 20, 1.0f, 0.7f,0.7f,0.7f,1, 1);
        }
        if(g_screen==SCR_MULTIPLAYER){
            draw_rect((float)g_gui_w/2 - 160, 40, 320, (float)g_gui_h - 110, 0,0,0,0.35f);
            draw_text_centered("Scanning for games on your local network...", (float)g_gui_w/2, (float)g_gui_h/2 - 20, 1.0f, 0.7f,0.7f,0.7f,1, 1);
        }
    }

    /* draw widgets */
    for(int i=0;i<g_btn_count;i++) draw_mc_button(&g_btns[i]);
    for(int i=0;i<g_slider_count;i++) draw_mc_slider(&g_sliders[i]);
    for(int i=0;i<g_toggle_count;i++) draw_mc_toggle(&g_toggles[i]);

    /* debug: visible marker to confirm 2D pipeline */
    draw_rect(6,6,80,20, 0.0f,1.0f,0.0f,0.95f);
    for(int i=0;i<g_input_count;i++) draw_mc_input(&g_inputs[i]);

    /* footer on title */
    if(g_screen==SCR_TITLE){
        draw_text("Minecraft 26.4.1 (MCBlood / Blood 0.0.28)", 2, (float)g_gui_h - 10, 1.0f, 1,1,1,1, 1);
        const char *right = "Maazstudio - Clean-Room Build";
        int rw = font_text_width(right, 1.0f);
        draw_text(right, (float)g_gui_w - rw - 2, (float)g_gui_h - 10, 1.0f, 1,1,1,1, 1);
    }

    draw_modal();
}

static int dx_init(HWND hwnd){
    DXGI_SWAP_CHAIN_DESC sd; memset(&sd,0,sizeof(sd));
    sd.BufferCount = 1;
    sd.BufferDesc.Width = g_width;
    sd.BufferDesc.Height = g_height;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT flags = 0;
    HRESULT hr = D3D10CreateDeviceAndSwapChain(NULL, D3D10_DRIVER_TYPE_HARDWARE, NULL, flags, D3D10_SDK_VERSION, &sd, &g_swap, &g_dev);
    if(FAILED(hr)){
        hr = D3D10CreateDeviceAndSwapChain(NULL, D3D10_DRIVER_TYPE_WARP, NULL, 0, D3D10_SDK_VERSION, &sd, &g_swap, &g_dev);
    }
    if(FAILED(hr)) return 0;
    if(!dx_create_rtv()) return 0;
    if(!dx_init_pipeline()) return 0;
    if(!tex_make_white()) return 0;
    return 1;
}

static void dx_shutdown(void){
    tex_destroy(&g_white_tex);
    tex_destroy(&g_font);
    for(int i=0;i<6;i++) tex_destroy(&g_tex_panorama[i]);
    tex_destroy(&g_tex_overlay);
    tex_destroy(&g_tex_logo);
    tex_destroy(&g_tex_edition);
    tex_destroy(&g_tex_btn);
    tex_destroy(&g_tex_btn_hi);
    tex_destroy(&g_tex_btn_dis);
    tex_destroy(&g_tex_slider);
    tex_destroy(&g_tex_slider_handle);
    tex_destroy(&g_tex_slider_handle_hi);
    tex_destroy(&g_tex_options_bg);
    tex_destroy(&g_tex_menu_bg);
    if(g_blend){ ID3D10BlendState_Release(g_blend); g_blend=NULL; }
    if(g_sampler_point){ ID3D10SamplerState_Release(g_sampler_point); g_sampler_point=NULL; }
    if(g_sampler_linear){ ID3D10SamplerState_Release(g_sampler_linear); g_sampler_linear=NULL; }
    if(g_rast){ ID3D10RasterizerState_Release(g_rast); g_rast=NULL; }
    if(g_ds_off){ ID3D10DepthStencilState_Release(g_ds_off); g_ds_off=NULL; }
    if(g_ds_on){ ID3D10DepthStencilState_Release(g_ds_on); g_ds_on=NULL; }
    if(g_vb_2d){ ID3D10Buffer_Release(g_vb_2d); g_vb_2d=NULL; }
    if(g_vb_cube){ ID3D10Buffer_Release(g_vb_cube); g_vb_cube=NULL; }
    if(g_cb_2d){ ID3D10Buffer_Release(g_cb_2d); g_cb_2d=NULL; }
    if(g_cb_cube){ ID3D10Buffer_Release(g_cb_cube); g_cb_cube=NULL; }
    if(g_vs_2d){ ID3D10VertexShader_Release(g_vs_2d); g_vs_2d=NULL; }
    if(g_ps_2d){ ID3D10PixelShader_Release(g_ps_2d); g_ps_2d=NULL; }
    if(g_il_2d){ ID3D10InputLayout_Release(g_il_2d); g_il_2d=NULL; }
    dx_release_rtv();
    if(g_swap){ IDXGISwapChain_Release(g_swap); g_swap=NULL; }
    if(g_dev){ ID3D10Device_Release(g_dev); g_dev=NULL; }
}

static void to_wide(const char *src, wchar_t *dst, int dstc){
    MultiByteToWideChar(CP_UTF8,0,src,-1,dst,dstc);
}

static void load_tex_if_exists(Tex *t, const char *name){
    char p[MAX_PATH*2]; join_path(p,sizeof(p), g_cache_dir, name);
    if(!file_exists_a(p)) return;
    wchar_t wp[MAX_PATH*2]; to_wide(p, wp, MAX_PATH*2);
    tex_load_png(t, wp);
}

static void load_assets(void){
    char p[MAX_PATH*2];
    char dbg[256];
    /* font */
    join_path(p,sizeof(p), g_cache_dir, "ascii.png");
    if(file_exists_a(p)){
        wchar_t wp[MAX_PATH*2]; to_wide(p, wp, MAX_PATH*2);
        font_load(wp);
    }
    _snprintf(dbg,sizeof(dbg),"font srv=%p size=%dx%d ready=%d", (void*)g_font.srv, g_font.w, g_font.h, g_font_ready); log_debug(dbg);
    /* panorama */
    const char *pano_names[6] = {"panorama_0.png","panorama_1.png","panorama_2.png","panorama_3.png","panorama_4.png","panorama_5.png"};
    g_panorama_ok = 1;
    for(int i=0;i<6;i++){
        load_tex_if_exists(&g_tex_panorama[i], pano_names[i]);
        if(!g_tex_panorama[i].srv) g_panorama_ok = 0;
        /* 26.4.1 jar may ship 1x1 placeholder panoramas; treat as invalid */
        if(g_tex_panorama[i].srv && (g_tex_panorama[i].w <= 4 || g_tex_panorama[i].h <= 4)) {
            _snprintf(dbg,sizeof(dbg),"panorama_%d too small (%dx%d), ignoring", i, g_tex_panorama[i].w, g_tex_panorama[i].h); log_debug(dbg);
            g_panorama_ok = 0;
        }
    }
    load_tex_if_exists(&g_tex_overlay, "panorama_overlay.png"); g_overlay_ok = (g_tex_overlay.srv!=NULL);
    if(g_tex_overlay.srv && (g_tex_overlay.w <= 4 || g_tex_overlay.h <= 4)) {
        /* tiny placeholder overlay - ignore so we don't wash screen */
        _snprintf(dbg,sizeof(dbg),"overlay too small (%dx%d), ignoring", g_tex_overlay.w, g_tex_overlay.h); log_debug(dbg);
        g_overlay_ok = 0;
    }
    load_tex_if_exists(&g_tex_logo, "minecraft.png"); g_logo_ok = (g_tex_logo.srv!=NULL);
    load_tex_if_exists(&g_tex_edition, "edition.png"); g_edition_ok = (g_tex_edition.srv!=NULL);
    load_tex_if_exists(&g_tex_btn, "button.png");
    load_tex_if_exists(&g_tex_btn_hi, "button_highlighted.png");
    load_tex_if_exists(&g_tex_btn_dis, "button_disabled.png");
    g_btn_tex_ok = (g_tex_btn.srv!=NULL);
    /* TEMP: force visible programmatic UI while diagnosing texture draw */
    g_btn_tex_ok = 0;
    g_logo_ok = 0;
    load_tex_if_exists(&g_tex_slider, "slider.png");
    load_tex_if_exists(&g_tex_slider_handle, "slider_handle.png");
    load_tex_if_exists(&g_tex_slider_handle_hi, "slider_handle_highlighted.png");
    g_slider_tex_ok = (g_tex_slider_handle.srv!=NULL);
    load_tex_if_exists(&g_tex_options_bg, "options_background.png"); g_options_bg_ok = (g_tex_options_bg.srv!=NULL);
    load_tex_if_exists(&g_tex_menu_bg, "menu_background.png"); g_menu_bg_ok = (g_tex_menu_bg.srv!=NULL);
    _snprintf(dbg,sizeof(dbg),"assets: pano_ok=%d overlay_ok=%d logo_ok=%d btn_ok=%d menu_bg_ok=%d", g_panorama_ok,g_overlay_ok,g_logo_ok,g_btn_tex_ok,g_menu_bg_ok); log_debug(dbg);
}

static void ui_init(void){
    g_screen = SCR_TITLE;
    g_splash_idx = (int)(mb_time_ms_impl() % SPLASH_COUNT);
    ui_build_screen();
}

/* ----------- Exported run loop ----------- */
static int mb_run_ui_impl(int smoke_only){
    log_debug("=== MCBlood start ===");
    find_jar_and_assets();
    { char dbg[512]; _snprintf(dbg,sizeof(dbg),"jar=%s assets=%s", g_jar_path, g_assets_dir); log_debug(dbg); }
    ensure_cache_dir();
    log_debug("cache ready");
    extract_assets_from_jar();
    log_debug("extract done");
    sound_init();

    /* Create window */
    HINSTANCE hinst = GetModuleHandleA(NULL);
    WNDCLASSA wc; memset(&wc,0,sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hinst;
    wc.lpszClassName = "MCBloodDX10";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    RegisterClassA(&wc);

    RECT wr = {0,0,WND_W_DEF,WND_H_DEF};
    AdjustWindowRect(&wr, WS_OVERLAPPEDWINDOW, FALSE);
    g_hwnd = CreateWindowA("MCBloodDX10", "Minecraft: Blood Edition 26.4.1 (Maazstudio)",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT,
        wr.right-wr.left, wr.bottom-wr.top,
        NULL, NULL, hinst, NULL);
    if(!g_hwnd) return 1;
    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);
    update_gui_scale();

    /* COM init for WIC */
    CoInitializeEx(NULL, COINIT_MULTITHREADED);

    if(!dx_init(g_hwnd)){
        /* Fallback: keep window alive with GDI message */
        MessageBoxA(g_hwnd, "DirectX 10 initialization failed. Your GPU/driver may not support DX10.", "MCBlood", MB_OK|MB_ICONERROR);
        DestroyWindow(g_hwnd);
        CoUninitialize();
        return 1;
    }
    log_debug("dx_init ok");

    load_assets();
    update_gui_scale();
    ui_init();
    { char dbg[256]; _snprintf(dbg,sizeof(dbg),"ui_init done btns=%d sliders=%d toggles=%d gui=%dx%d scale=%d win=%dx%d", g_btn_count, g_slider_count, g_toggle_count, g_gui_w, g_gui_h, g_gui_scale, g_width, g_height); log_debug(dbg); }

    if(smoke_only){
        /* render a frame then exit */
        dx_begin_frame();
        draw_screen();
        dx_flush_quads();
        IDXGISwapChain_Present(g_swap, 1, 0);
        dx_shutdown();
        if(g_hwnd) DestroyWindow(g_hwnd);
        CoUninitialize();
        return 0;
    }

    uint64_t last = mb_time_ms_impl();
    while(!g_should_close){
        MSG msg;
        while(PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)){
            if(msg.message == WM_QUIT){ g_should_close = 1; break; }
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }
        if(g_should_close) break;

        /* handle resize */
        static int last_w=0,last_h=0;
        if(g_width!=last_w || g_height!=last_h){
            last_w=g_width; last_h=g_height;
            if(g_swap && g_width>0 && g_height>0){
                dx_flush_quads();
                dx_resize(g_width,g_height);
            }
        }

        uint64_t now = mb_time_ms_impl();
        float dt = (float)(now - last) / 1000.0f;
        if(dt < 0) dt = 0; if(dt > 0.1f) dt = 0.1f;
        last = now;
        g_time_s += dt;
        /* MC panorama spin */
        g_panorama_spin += dt * 20.0f * 1.0f * 0.1f;

        /* Game input/mode handling */
        if(g_screen == SCR_GAME){
            /* mouse capture delta */
            if(g_mouse_captured){
                POINT cur; GetCursorPos(&cur);
                POINT center; center.x = g_width/2; center.y = g_height/2; ClientToScreen(g_hwnd, &center);
                g_mouse_dx_accum += (int)(cur.x - center.x);
                g_mouse_dy_accum += (int)(cur.y - center.y);
                SetCursorPos(center.x, center.y);
            }
            /* key toggles */
            static int e_was=0, esc_was_g=0, lmb_was=0, rmb_was=0;
            if(g_keys['E'] && !e_was){ g_inv_open = !g_inv_open; if(g_inv_open){ g_mouse_captured=0; ShowCursor(TRUE);} else { g_mouse_captured=1; ShowCursor(FALSE); g_last_mouse_x=g_mouse_x; g_last_mouse_y=g_mouse_y; } }
            e_was = g_keys['E'];
            if(g_keys[VK_ESCAPE] && !esc_was_g){
                if(g_inv_open){ g_inv_open=0; g_mouse_captured=1; ShowCursor(FALSE); }
                else { game_pause(); }
            }
            esc_was_g = g_keys[VK_ESCAPE];
            /* hotbar select */
            for(int k=0;k<9;k++){ if(g_keys['1'+k]) g_hotbar_sel = k; }
            /* mouse buttons: use GetAsyncKeyState for RMB too */
            int lmb = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
            int rmb = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
            if(lmb && !lmb_was && g_mouse_captured && !g_inv_open){ game_attack_or_break(); }
            if(rmb && !rmb_was && g_mouse_captured && !g_inv_open){ game_place_block(); }
            lmb_was=lmb; rmb_was=rmb;

            game_tick(dt);

            /* render 3D world */
            /* sky clear */
            float sky[4] = {0.53f, 0.71f, 0.95f, 1.0f};
            ID3D10Device_ClearRenderTargetView(g_dev, g_rtv, sky);
            if(g_dsv) ID3D10Device_ClearDepthStencilView(g_dev, g_dsv, D3D10_CLEAR_DEPTH, 1.0f, 0);
            dx_setup_2d();
            game_render_3d();
            dx_setup_2d();
            game_render_hud();
            if(g_inv_open) game_render_inventory();
            dx_flush_quads();
            IDXGISwapChain_Present(g_swap, 1, 0);
            mb_sleep_ms_impl(1);
            continue;
        }

        if(g_screen == SCR_PAUSE){
            /* pause screen uses normal UI but keep world frozen in background (just darken) */
            static int esc_was_p = 0;
            if(g_keys[VK_ESCAPE] && !esc_was_p){
                g_mouse_captured=1; ShowCursor(FALSE); g_screen=SCR_GAME; mb_sleep_ms_impl(100);
            }
            esc_was_p = g_keys[VK_ESCAPE];
            ui_update();
            float sky[4] = {0.25f,0.33f,0.45f,1.0f};
            ID3D10Device_ClearRenderTargetView(g_dev, g_rtv, sky);
            if(g_dsv) ID3D10Device_ClearDepthStencilView(g_dev, g_dsv, D3D10_CLEAR_DEPTH, 1.0f, 0);
            dx_setup_2d();
            /* draw paused world behind */
            game_render_3d();
            dx_setup_2d();
            draw_rect(0,0,(float)g_gui_w,(float)g_gui_h,0,0,0,0.45f);
            draw_text_centered("Game Menu", (float)g_gui_w/2, (float)g_gui_h/2 - 80, 2.0f, 1,1,1,1,1);
            for(int i=0;i<g_btn_count;i++) draw_mc_button(&g_btns[i]);
            for(int i=0;i<g_slider_count;i++) draw_mc_slider(&g_sliders[i]);
            for(int i=0;i<g_toggle_count;i++) draw_mc_toggle(&g_toggles[i]);
            for(int i=0;i<g_input_count;i++) draw_mc_input(&g_inputs[i]);
            draw_modal();
            dx_flush_quads();
            IDXGISwapChain_Present(g_swap, 1, 0);
            mb_sleep_ms_impl(1);
            continue;
        }

        ui_update();

        dx_begin_frame();
        draw_screen();
        dx_flush_quads();
        IDXGISwapChain_Present(g_swap, 1, 0);
        static int first_frame_logged = 0;
        if(!first_frame_logged){ log_debug("first frame presented"); first_frame_logged=1; }

        mb_sleep_ms_impl(1);
    }

    dx_shutdown();
    if(g_hwnd){ DestroyWindow(g_hwnd); g_hwnd=NULL; }
    CoUninitialize();
    return 0;
}

/* ---------- Exported C ABI for Blood FFI ---------- */
#ifdef __cplusplus
extern "C" {
#endif

__declspec(dllexport) int32_t mb_window_create(int32_t width, int32_t height) {
    /* Legacy API: create window only (used by old main.blood). For new MCBlood we use mb_run_ui. */
    (void)width; (void)height;
    return 0; /* signal to old path that window not created here; new main uses mb_run_ui */
}
__declspec(dllexport) int32_t mb_window_poll(void) { return g_should_close ? 0 : 1; }
__declspec(dllexport) void mb_window_present(const uint32_t *pixels, int32_t width, int32_t height) { (void)pixels;(void)width;(void)height; }
__declspec(dllexport) void mb_window_close(void) { g_should_close = 1; }
__declspec(dllexport) int32_t mb_window_should_close(void) { return g_should_close ? 1 : 0; }
__declspec(dllexport) int32_t mb_window_width(void) { return g_width; }
__declspec(dllexport) int32_t mb_window_height(void) { return g_height; }
__declspec(dllexport) int32_t mb_window_key_down(int32_t vk) { if(vk>=0 && vk<256) return g_keys[vk]?1:0; return 0; }
__declspec(dllexport) void mb_window_sleep_ms(int32_t ms) { mb_sleep_ms_impl(ms); }
__declspec(dllexport) uint64_t mb_time_ms(void) { return mb_time_ms_impl(); }

__declspec(dllexport) int32_t mb_run_ui(int32_t smoke_only) {
    return mb_run_ui_impl(smoke_only ? 1 : 0);
}

#ifdef __cplusplus
}
#endif

#else /* !_WIN32 - Linux/macOS stubs so Blood build can link */

static int g_stub_should_close = 0;
static uint64_t g_stub_ticks = 0;

int32_t mb_window_create(int32_t width, int32_t height) { (void)width; (void)height; return 0; }
int32_t mb_window_poll(void) { return 0; }
void mb_window_present(const uint32_t *pixels, int32_t width, int32_t height) { (void)pixels; (void)width; (void)height; }
void mb_window_close(void) { g_stub_should_close = 1; }
int32_t mb_window_should_close(void) { return g_stub_should_close; }
int32_t mb_window_width(void) { return 854; }
int32_t mb_window_height(void) { return 480; }
int32_t mb_window_key_down(int32_t vk) { (void)vk; return 0; }
void mb_window_sleep_ms(int32_t ms) { (void)ms; }
uint64_t mb_time_ms(void) { g_stub_ticks += 16; return g_stub_ticks; }
int32_t mb_run_ui(int32_t smoke_only) { (void)smoke_only; return 0; }

#endif /* _WIN32 */

