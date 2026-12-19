#pragma once
#include "base.hpp"
using namespace D2D1;
Com<ID2D1Factory> d2d;
Com<IDWriteFactory> writer;
Com<IWICImagingFactory> wic;
// Only cache decoded thumbnails. Never retain a full desktop or source file handle.
std::map<wstring,Com<IWICBitmap>> thumbnails;
bool initDraw(){
    return SUCCEEDED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,d2d.put()))&&
        SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),(IUnknown**)writer.put()))&&
        SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(wic.put())));
}
struct Box {
    float x,y,w,h;
    D2D1_RECT_F rect()const{return RectF(x,y,x+w,y+h);}
    bool contains(float a,float b)const{return a>=x&&b>=y&&a<x+w&&b<y+h;}
};
unsigned fg(){return opt.dark?0xf7f8fa:0x20232c;}
unsigned sub(){return opt.dark?0xb9bec9:0x5b6370;}
unsigned card(){return opt.dark?0x303239:0xffffff;}
unsigned bg(){return opt.dark?0x212229:0xf2f4f8;}
unsigned contrast(){return opt.dark?0xffffff:0x000000;}
struct Canvas {
    int width,height;
    float scale;
    HDC dc=nullptr;
    HBITMAP bitmap=nullptr;
    HGDIOBJ prev=nullptr;
    void* pixels=nullptr;
    Com<ID2D1DCRenderTarget> rt;
    Com<ID2D1SolidColorBrush> brush;
    bool valid=false,drawing=false;
    Canvas(int w,int h,float s):width(w),height(h),scale(s){
        BITMAPINFO info{};
        auto& head=info.bmiHeader;
        head.biSize=sizeof(head);head.biWidth=w;head.biHeight=-h;
        head.biPlanes=1;head.biBitCount=32;
        dc=CreateCompatibleDC(nullptr);
        bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
        if(!dc||!bitmap)return;
        prev=SelectObject(dc,bitmap);
        auto prop=RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
        RECT r={0,0,w,h};
        if(FAILED(d2d->CreateDCRenderTarget(&prop,rt.put()))||FAILED(rt->BindDC(dc,&r))||
           FAILED(rt->CreateSolidColorBrush(ColorF(0u),brush.put())))return;
        rt->BeginDraw();drawing=true;
        rt->SetTransform(Matrix3x2F::Scale(s,s));
        rt->Clear(ColorF(0,0.f));
        rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        valid=true;
    }
    ~Canvas(){
        end();brush.reset();rt.reset();
        if(prev)SelectObject(dc,prev);
        if(bitmap)DeleteObject(bitmap);
        if(dc)DeleteDC(dc);
    }
    bool end(){
        if(drawing){drawing=false;valid=SUCCEEDED(rt->EndDraw());}
        return valid;
    }
    ID2D1SolidColorBrush* ink(unsigned c,float a=1){
        brush->SetColor(ColorF(c,a));return brush;
    }
    void round(Box b,float r,unsigned c,float a=1,float edge=0){
        if(!valid)return;
        auto rr=RoundedRect(b.rect(),r,r);
        if(edge)rt->DrawRoundedRectangle(rr,ink(c,a),edge);else rt->FillRoundedRectangle(rr,ink(c,a));
    }
    void text(const wstring& value,Box b,float size,unsigned color,int weight=400,int align=0,
              const wchar_t* family=L"Microsoft YaHei UI",float opacity=1){
        if(!valid||value.empty()||b.w<=0)return;
        Com<IDWriteTextFormat> f;
        if(FAILED(writer->CreateTextFormat(family,nullptr,(DWRITE_FONT_WEIGHT)weight,DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL,size,L"zh-CN",f.put())))return;
        f->SetTextAlignment(align==1?DWRITE_TEXT_ALIGNMENT_CENTER:align==2?DWRITE_TEXT_ALIGNMENT_TRAILING:DWRITE_TEXT_ALIGNMENT_LEADING);
        f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};
        Com<IDWriteInlineObject> ellipsis;
        writer->CreateEllipsisTrimmingSign(f,ellipsis.put());
        f->SetTrimming(&trim,ellipsis);
        rt->DrawText(value.c_str(),(UINT32)value.size(),f,b.rect(),ink(color,opacity),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    void glyph(int code,Box b,float size,unsigned color){
        text(wstring(1,wchar_t(code)),b,size,color,400,1,L"Segoe Fluent Icons");
    }
    bool drawSource(IWICBitmapSource* source,Box b,float radius=0,float alpha=1){
        if(!source||!valid)return false;
        Com<IWICFormatConverter> conv;
        Com<ID2D1Bitmap> image;
        if(FAILED(wic->CreateFormatConverter(conv.put()))||FAILED(conv->Initialize(source,GUID_WICPixelFormat32bppPBGRA,
           WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))||
           FAILED(rt->CreateBitmapFromWicBitmap(conv,nullptr,image.put())))return false;
        // WIC reports pixels via out parameters even on older MinGW ABIs.
        UINT widthPx=0,heightPx=0;
        if(FAILED(conv->GetSize(&widthPx,&heightPx)))return false;
        float xDpi=96,yDpi=96; image->GetDpi(&xDpi,&yDpi);
        auto size=SizeF(widthPx*96.f/xDpi,heightPx*96.f/yDpi);
        float ratio=min(size.width/b.w,size.height/b.h);
        auto orig=RectF((size.width-b.w*ratio)/2,(size.height-b.h*ratio)/2,(size.width+b.w*ratio)/2,(size.height+b.h*ratio)/2);
        Com<ID2D1RoundedRectangleGeometry> clip;
        Com<ID2D1Layer> layer;
        if(radius&&SUCCEEDED(d2d->CreateRoundedRectangleGeometry(RoundedRect(b.rect(),radius,radius),clip.put()))&&
            SUCCEEDED(rt->CreateLayer(nullptr,layer.put())))rt->PushLayer(LayerParameters(b.rect(),clip),layer);
        rt->DrawBitmap(image,b.rect(),alpha,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,orig);
        if(layer)rt->PopLayer();
        return true;
    }
    bool photo(const wstring& path,Box b,float radius=0,float opacity=1){
        bool small=b.w*scale<=580&&b.h*scale<=340;
        wstring key;
        if(small){
            key=path+L"|"+to_wstring(int(b.w*scale))+L"x"+to_wstring(int(b.h*scale));
            auto it=thumbnails.find(key);
            if(it!=thumbnails.end())return drawSource(it->second,b,radius,opacity);
        }
        Com<IWICBitmapDecoder> decoder;
        Com<IWICBitmapFrameDecode> frame;
        if(FAILED(wic->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,decoder.put()))||
            FAILED(decoder->GetFrame(0,frame.put())))return false;
        UINT w=0,h=0;
        if(FAILED(frame->GetSize(&w,&h))||!w||!h)return false;
        float factor=max(b.w*scale/w,b.h*scale/h);
        Com<IWICBitmapScaler> resize;
        IWICBitmapSource* source=frame;
        if(factor<0.75f&&SUCCEEDED(wic->CreateBitmapScaler(resize.put()))&&
           SUCCEEDED(resize->Initialize(frame,max(1u,UINT(w*factor)),max(1u,UINT(h*factor)),WICBitmapInterpolationModeFant)))
            source=resize;
        if(small&&SUCCEEDED(source->GetSize(&w,&h))&&uint64_t(w)*h<=240000){
            if(thumbnails.size()>=36)thumbnails.clear();
            auto &copy=thumbnails[key];
            if(SUCCEEDED(wic->CreateBitmapFromSource(source,WICBitmapCacheOnLoad,copy.put())))
                return drawSource(copy,b,radius,opacity);
            thumbnails.erase(key);
        }
        return drawSource(source,b,radius,opacity);
    }
    bool overlay(Canvas& src,float x,float y){
        if(!src.end())return false;
        Com<IWICBitmap> image;
        return SUCCEEDED(wic->CreateBitmapFromMemory(src.width,src.height,GUID_WICPixelFormat32bppPBGRA,
            src.width*4,src.width*src.height*4,(BYTE*)src.pixels,image.put()))&&
            drawSource(image,{x,y,src.width/scale,src.height/scale});
    }
    void icon(const wstring& name,const wstring& path,Box b,int fallback=0xe71d){
        if(!name.empty()&&photo(media+L"\\icons\\"+name+L".png",b))return;
        if(!path.empty()){
            SHFILEINFOW info{};
            if(SHGetFileInfoW(path.c_str(),0,&info,sizeof(info),SHGFI_ICON|SHGFI_LARGEICON)){
                Com<IWICBitmap> source;
                wic->CreateBitmapFromHICON(info.hIcon,source.put());DestroyIcon(info.hIcon);
                if(drawSource(source,b,7))return;
            }
        }
        round(b,9,card());glyph(fallback,b,b.w*.58f,accent());
    }
    bool present(HWND w,int x,int y,BYTE opacity=255){
        if(!end())return false;
        POINT dest{x,y},zero{};SIZE size{width,height};
        BLENDFUNCTION blend{AC_SRC_OVER,0,opacity,AC_SRC_ALPHA};
        return UpdateLayeredWindow(w,nullptr,&dest,&size,dc,&zero,0,&blend,ULW_ALPHA)!=0;
    }
    bool png(const wstring& path){
        if(!end())return false;
        Com<IWICStream> stream;
        Com<IWICBitmapEncoder> enc;
        Com<IWICBitmapFrameEncode> frame;
        Com<IWICBitmap> source;
        auto fmt=GUID_WICPixelFormat32bppBGRA;
        return SUCCEEDED(wic->CreateBitmapFromMemory(width,height,GUID_WICPixelFormat32bppPBGRA,width*4,width*height*4,(BYTE*)pixels,source.put()))
            &&SUCCEEDED(wic->CreateStream(stream.put()))&&SUCCEEDED(stream->InitializeFromFilename(path.c_str(),GENERIC_WRITE))
            &&SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng,nullptr,enc.put()))&&SUCCEEDED(enc->Initialize(stream,WICBitmapEncoderNoCache))
            &&SUCCEEDED(enc->CreateNewFrame(frame.put(),nullptr))&&SUCCEEDED(frame->Initialize(nullptr))
            &&SUCCEEDED(frame->SetSize(width,height))&&SUCCEEDED(frame->SetPixelFormat(&fmt))
            &&SUCCEEDED(frame->WriteSource(source,nullptr))&&SUCCEEDED(frame->Commit())&&SUCCEEDED(enc->Commit());
    }
};

// The dock bitmap is uploaded only after a content change. Position animation
// reuses the same surface. On drivers without DComp use the layered HWND path.
struct Composition {
    Com<ID3D11Device> device;
    Com<ID3D11DeviceContext> context;
    Com<IDCompositionDevice> compositor;
    Com<IDCompositionTarget> target;
    Com<IDCompositionVisual> visual;
    bool init(HWND w){
        using Create=HRESULT(WINAPI*)(IDXGIDevice*,REFIID,void**);
        static HMODULE module=LoadLibraryW(L"dcomp.dll");
        static auto create=(Create)GetProcAddress(module,"DCompositionCreateDevice");
        Com<IDXGIDevice> dxgi;
        if(!create||FAILED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
            nullptr,0,D3D11_SDK_VERSION,device.put(),nullptr,context.put())))return false;
        return SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(dxgi.put())))&&
          SUCCEEDED(create(dxgi,__uuidof(IDCompositionDevice),(void**)compositor.put()))&&
          SUCCEEDED(compositor->CreateTargetForHwnd(w,TRUE,target.put()))&&
          SUCCEEDED(compositor->CreateVisual(visual.put()))&&SUCCEEDED(target->SetRoot(visual));
    }
    bool update(Canvas& c){
        if(!c.end()||!visual)return false;
        Com<IDCompositionSurface> surface;
        Com<IDXGISurface> image;
        Com<ID3D11Texture2D> texture;
        POINT p{};
        if(FAILED(compositor->CreateSurface(c.width,c.height,DXGI_FORMAT_B8G8R8A8_UNORM,DXGI_ALPHA_MODE_PREMULTIPLIED,surface.put()))||
           FAILED(surface->BeginDraw(nullptr,__uuidof(IDXGISurface),(void**)image.put(),&p)))return false;
        bool ok=SUCCEEDED(image->QueryInterface(IID_PPV_ARGS(texture.put())));
        if(ok){
            D3D11_BOX region{UINT(p.x),UINT(p.y),0,UINT(p.x+c.width),UINT(p.y+c.height),1};
            context->UpdateSubresource(texture,0,&region,c.pixels,c.width*4,0);
            context->Flush();
        }
        HRESULT result=surface->EndDraw();
        return ok&&SUCCEEDED(result)&&SUCCEEDED(visual->SetContent(surface))&&SUCCEEDED(compositor->Commit());
    }
};
