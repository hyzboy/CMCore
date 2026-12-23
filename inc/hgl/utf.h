#pragma once

#include<hgl/type/String.h>

namespace hgl
{
    int get_u16_to_u8_length(const u16char *src,int src_size);
    int get_u8_to_u16_length(const u8char *src,int src_size);

    int             u16_to_u8(u8char *,int,const u16char *,const int=-1);                           ///<转换u16char *到utf8格式的u8char *
    int             u8_to_u16(u16char *,int,const u8char *,const int=-1);                           ///<转换utf8格式的u8char *到u16char *

    u8char *        u16_to_u8(const u16char *,const int,int &);                                     ///<转换u16char *到utf8格式的u8char *
    u16char *       u8_to_u16(const u8char *,const int,int &);                                      ///<转换utf8格式的u8char *到u16char *

    inline u8char * u16_to_u8(const u16char *str)
    {
        int len;
        return u16_to_u8(str,::hgl::strlen<u16char>(str)+1,len);
    }

    inline u16char *u8_to_u16(const u8char *str)
    {
        int len;
        return u8_to_u16(str,::hgl::strlen<u8char>(str)+1,len);
    }

    // 将 UTF-8 缓冲转换成 U16String (length 为源UTF-8字符/字节数，不含终止符)
    inline U16String to_u16(const u8char *u8_str,int length)
    {
        if(!u8_str||length<=0)
            return U16String();

        int dst_len=get_u8_to_u16_length(u8_str,length);
        if(dst_len<=0)
            return U16String();

        U16String out;
        u16char *buf=out.Resize(dst_len);      // 分配目标长度
        if(!buf)
            return U16String();

        u8_to_u16(buf,dst_len,u8_str,length);  // 填充
        return out;
    }

    inline U16String to_u16(const U8String &u8str)
    {
        return to_u16(u8str.c_str(),u8str.Length());
    }

    inline U16String to_u16(const u8char *str)
    {
        if(!str)
            return U16String();
        int src_len=::hgl::strlen(str);
        return to_u16(str,src_len);
    }

    // 将 UTF-16 缓冲转换成 U8String (length 为源UTF-16代码单元数，不含终止符)
    inline U8String to_u8(const u16char *wide_str,int length)
    {
        if(!wide_str||length<=0)
            return U8String();

        int dst_len=get_u16_to_u8_length(wide_str,length);
        if(dst_len<=0)
            return U8String();

        U8String out;
        u8char *buf=out.Resize(dst_len);
        if(!buf)
            return U8String();

        u16_to_u8(buf,dst_len,wide_str,length);
        return out;
    }

    inline U8String to_u8(const U16String &ws)
    {
        return to_u8(ws.c_str(),ws.Length());
    }

#if HGL_OS == HGL_OS_Windows
    inline OSString ToOSString(const char *str){return to_u16((u8char *)str);}      // char 视为 utf8
    inline OSString ToOSString(const u8char *str){return to_u16(str);}              // utf8 -> u16
    inline OSString ToOSString(const U8String &str){return to_u16(str.c_str(), (int)(str.Length()));}

    #define ToU16String ToOSString

    inline U8String ToU8String(const os_char *str){return to_u8(str,strlen(str));}
    inline U8String ToU8String(const OSString &str){return to_u8(str);}             // u16 -> utf8
#elif defined(HGL_SUPPORT_CHAR8_T)
    // 非Windows平台 os_char 是 char（UTF-8），而 U8String 使用 char8_t；
    // 两者只改变字符类型，不改变字节内容。
    inline OSString ToOSString(const char *str){return OSString(str);}
    inline OSString ToOSString(const u8char *str){return str?OSString(reinterpret_cast<const char *>(str),strlen(str)):OSString();}
    inline OSString ToOSString(const U8String &str){return OSString(reinterpret_cast<const char *>(str.c_str()),str.Length());}

    inline U8String ToU8String(const os_char *str){return str?U8String(reinterpret_cast<const u8char *>(str),strlen(str)):U8String();}
    inline U8String ToU8String(const OSString &str){return U8String(reinterpret_cast<const u8char *>(str.c_str()),str.Length());}
#else
    inline OSString ToOSString(const char *str){return OSString(str);}              // 非Windows直接用UTF-8
    inline OSString ToOSString(const U8String &str){return OSString(reinterpret_cast<const char *>(str.c_str()),str.Length());}

    inline U8String ToU8String(const os_char *str){return U8String(reinterpret_cast<const u8char *>(str));}           // 已经是utf8
    inline U8String ToU8String(const OSString &str){return U8String(reinterpret_cast<const u8char *>(str.c_str()),str.Length());}
#endif//

#if HGL_OS != HGL_OS_Windows
    inline U8String to_u8(const wchar_t *wide_str,int length)
    {
        if(!wide_str||length<=0)
            return U8String();

        if(length>INT_MAX/4)
            return U8String();

        U8String out;
        u8char *buf=out.Resize(length*4);
        if(!buf)
            return U8String();

        int dst=0;

        for(int i=0;i<length;i++)
        {
            uint32 cp=(uint32)wide_str[i];

            if(cp>0x10FFFF||(cp>=0xD800&&cp<=0xDFFF))
                cp=0xFFFD;

            if(cp<=0x7F)
            {
                buf[dst++]=(u8char)cp;
            }
            else
            if(cp<=0x7FF)
            {
                buf[dst++]=(u8char)(0xC0|(cp>>6));
                buf[dst++]=(u8char)(0x80|(cp&0x3F));
            }
            else
            if(cp<=0xFFFF)
            {
                buf[dst++]=(u8char)(0xE0|(cp>>12));
                buf[dst++]=(u8char)(0x80|((cp>>6)&0x3F));
                buf[dst++]=(u8char)(0x80|(cp&0x3F));
            }
            else
            {
                buf[dst++]=(u8char)(0xF0|(cp>>18));
                buf[dst++]=(u8char)(0x80|((cp>>12)&0x3F));
                buf[dst++]=(u8char)(0x80|((cp>>6)&0x3F));
                buf[dst++]=(u8char)(0x80|(cp&0x3F));
            }
        }

        out.Resize(dst);
        return out;
    }

    inline U8String to_u8(const wchar_t *wide_str)
    {
        return wide_str?to_u8(wide_str,::hgl::strlen(wide_str)):U8String();
    }

    inline WideString to_wide(const u8char *u8_str,int length)
    {
        if(!u8_str||length<=0)
            return WideString();

        WideString out;
        wchar_t *buf=out.Resize(length);
        if(!buf)
            return WideString();

        int src=0,dst=0;

        while(src<length)
        {
            const uint8 b0=(uint8)u8_str[src];
            uint32 cp=0xFFFD;
            int n=1;

            if(b0<0x80)
            {
                cp=b0;
            }
            else
            if((b0&0xE0)==0xC0&&src+1<length)
            {
                const uint8 b1=(uint8)u8_str[src+1];
                if((b1&0xC0)==0x80)
                {
                    const uint32 v=((uint32)(b0&0x1F)<<6)|(b1&0x3F);
                    if(v>=0x80)
                    {
                        cp=v;
                        n=2;
                    }
                }
            }
            else
            if((b0&0xF0)==0xE0&&src+2<length)
            {
                const uint8 b1=(uint8)u8_str[src+1];
                const uint8 b2=(uint8)u8_str[src+2];
                if((b1&0xC0)==0x80&&(b2&0xC0)==0x80)
                {
                    const uint32 v=((uint32)(b0&0x0F)<<12)|((uint32)(b1&0x3F)<<6)|(b2&0x3F);
                    if(v>=0x800&&(v<0xD800||v>0xDFFF))
                    {
                        cp=v;
                        n=3;
                    }
                }
            }
            else
            if((b0&0xF8)==0xF0&&src+3<length)
            {
                const uint8 b1=(uint8)u8_str[src+1];
                const uint8 b2=(uint8)u8_str[src+2];
                const uint8 b3=(uint8)u8_str[src+3];
                if((b1&0xC0)==0x80&&(b2&0xC0)==0x80&&(b3&0xC0)==0x80)
                {
                    const uint32 v=((uint32)(b0&0x07)<<18)|((uint32)(b1&0x3F)<<12)|((uint32)(b2&0x3F)<<6)|(b3&0x3F);
                    if(v>=0x10000&&v<=0x10FFFF)
                    {
                        cp=v;
                        n=4;
                    }
                }
            }

            buf[dst++]=(wchar_t)cp;
            src+=n;
        }

        out.Resize(dst);
        return out;
    }

    template<size_t WCHAR_SIZE>
    inline WideString to_wide(const OSString &str)
    {
        const U8String u8=ToU8String(str);
        return to_wide(u8.c_str(),u8.Length());
    }
#endif//

#if defined(HGL_SUPPORT_CHAR8_T) && HGL_OS == HGL_OS_Windows
    inline U8String ToU8String(const AnsiString &str)
    {
        return U8String((const u8char *)str.c_str(),str.Length());
    }
#endif//

    namespace endian
    {
        struct BOMFileHeader;
    }

    const endian::BOMFileHeader *ParseBOM(const void *input);
}//namespace hgl
