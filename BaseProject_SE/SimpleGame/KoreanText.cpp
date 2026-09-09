#include "stdafx.h"
#include "Dependencies/glew.h"
#include "KoreanText.h"
#include <Windows.h>
#include <map>
#include <vector>
#include <algorithm>

namespace tutorial { namespace text {
namespace {
struct Label { GLuint texture=0;int width=0,height=0; };
HDC dc=nullptr;
std::map<int,HFONT> fonts;
std::map<std::pair<std::string,int>,Label> labels;
std::wstring Wide(const std::string& s){
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0);
    if(n<=0)return L"";
    std::wstring out(n,L'\0');
    MultiByteToWideChar(CP_UTF8,0,s.data(),static_cast<int>(s.size()),&out[0],n);return out;
}
HFONT Font(int size){
    auto found=fonts.find(size);if(found!=fonts.end())return found->second;
    HFONT font=CreateFontW(-size,0,0,0,FW_MEDIUM,FALSE,FALSE,FALSE,HANGUL_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"맑은 고딕");
    if(font)fonts[size]=font;return font;
}
void ClearLabels(){for(auto& entry:labels)if(entry.second.texture)glDeleteTextures(1,&entry.second.texture);labels.clear();}
}
bool Initialize(){if(!dc)dc=CreateCompatibleDC(nullptr);return dc&&Font(18);}
void Shutdown(){ClearLabels();for(auto& f:fonts)DeleteObject(f.second);fonts.clear();if(dc)DeleteDC(dc);dc=nullptr;}
int Measure(const std::string& s,int size){
    if(!dc||s.empty())return 0;
    HFONT font=Font(size);if(!font)return 0;HGDIOBJ old=SelectObject(dc,font);
    std::wstring wide=Wide(s);SIZE measured{};GetTextExtentPoint32W(dc,wide.data(),static_cast<int>(wide.size()),&measured);
    SelectObject(dc,old);return measured.cx;
}
void Draw(float x,float baseline,const std::string& s,Color color,int size){
    if(!dc||s.empty())return;
    auto key=std::make_pair(s,size);auto found=labels.find(key);
    if(found==labels.end()){
        // Timers and changing quest labels cannot grow GPU memory indefinitely.
        if(labels.size()>=256)ClearLabels();
        Label label;label.width=std::max(1,Measure(s,size)+4);label.height=size+10;
        BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=label.width;
        info.bmiHeader.biHeight=-label.height;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
        void* pixels=nullptr;HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
        if(!bitmap||!pixels){if(bitmap)DeleteObject(bitmap);return;}
        HGDIOBJ oldBitmap=SelectObject(dc,bitmap),oldFont=SelectObject(dc,Font(size));
        PatBlt(dc,0,0,label.width,label.height,BLACKNESS);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(255,255,255));
        std::wstring wide=Wide(s);TextOutW(dc,2,0,wide.data(),static_cast<int>(wide.size()));GdiFlush();
        const unsigned char* source=static_cast<const unsigned char*>(pixels);
        std::vector<unsigned char> rgba(static_cast<size_t>(label.width)*label.height*4);
        for(size_t i=0;i<rgba.size();i+=4){rgba[i]=rgba[i+1]=rgba[i+2]=255;rgba[i+3]=source[i];}
        SelectObject(dc,oldBitmap);SelectObject(dc,oldFont);DeleteObject(bitmap);
        glGenTextures(1,&label.texture);glBindTexture(GL_TEXTURE_2D,label.texture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,label.width,label.height,0,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        found=labels.emplace(key,label).first;
    }
    const Label& label=found->second;float y=baseline-size;
    glActiveTexture(GL_TEXTURE0);glEnable(GL_TEXTURE_2D);glBindTexture(GL_TEXTURE_2D,label.texture);
    glColor4f(color.r,color.g,color.b,1);glBegin(GL_QUADS);
    glTexCoord2f(0,0);glVertex2f(x,y);glTexCoord2f(1,0);glVertex2f(x+label.width,y);
    glTexCoord2f(1,1);glVertex2f(x+label.width,y+label.height);glTexCoord2f(0,1);glVertex2f(x,y+label.height);
    glEnd();glDisable(GL_TEXTURE_2D);
}
}}
