#include<hgl/io/LoadString.h>
#include<hgl/filesystem/FileSystem.h>
#include<hgl/Endian.h>
#include<limits.h>
#include<string>
namespace hgl
{
    namespace
    {
        inline uint16 ReadU16(const uint8 *p,const bool little_endian)
        {
            return little_endian?(uint16(p[0])|(uint16(p[1])<<8))
                                 :(uint16(p[1])|(uint16(p[0])<<8));
        }

        inline uint32 ReadU32(const uint8 *p,const bool little_endian)
        {
            if(little_endian)
                return uint32(p[0])|(uint32(p[1])<<8)|(uint32(p[2])<<16)|(uint32(p[3])<<24);

            return uint32(p[3])|(uint32(p[2])<<8)|(uint32(p[1])<<16)|(uint32(p[0])<<24);
        }

        inline uint32 SanitizeCodePoint(uint32 cp)
        {
            if(cp>0x10FFFF||(cp>=0xD800&&cp<=0xDFFF))
                return 0xFFFD;

            return cp;
        }

        inline int EncodeUTF8(uint32 cp,u8char *out)
        {
            cp=SanitizeCodePoint(cp);

            if(cp<=0x7F)
            {
                out[0]=u8char(cp);
                return 1;
            }

            if(cp<=0x7FF)
            {
                out[0]=u8char(0xC0|(cp>>6));
                out[1]=u8char(0x80|(cp&0x3F));
                return 2;
            }

            if(cp<=0xFFFF)
            {
                out[0]=u8char(0xE0|(cp>>12));
                out[1]=u8char(0x80|((cp>>6)&0x3F));
                out[2]=u8char(0x80|(cp&0x3F));
                return 3;
            }

            out[0]=u8char(0xF0|(cp>>18));
            out[1]=u8char(0x80|((cp>>12)&0x3F));
            out[2]=u8char(0x80|((cp>>6)&0x3F));
            out[3]=u8char(0x80|(cp&0x3F));
            return 4;
        }

        inline int EncodeUTF16(uint32 cp,u16char *out)
        {
            cp=SanitizeCodePoint(cp);

            if(cp<=0xFFFF)
            {
                out[0]=u16char(cp);
                return 1;
            }

            cp-=0x10000;
            out[0]=u16char(0xD800|(cp>>10));
            out[1]=u16char(0xDC00|(cp&0x3FF));
            return 2;
        }

        template<typename CH>
        inline int DecodeUTF16(const uint8 *data,const int byte_count,const bool little_endian,CH *out)
        {
            const int unit_count=byte_count>>1;
            int out_count=0;

            for(int i=0;i<unit_count;i++)
            {
                uint32 cp=ReadU16(data+i*2,little_endian);

                if(cp>=0xD800&&cp<=0xDBFF)
                {
                    if(i+1<unit_count)
                    {
                        const uint32 low=ReadU16(data+(i+1)*2,little_endian);

                        if(low>=0xDC00&&low<=0xDFFF)
                        {
                            cp=0x10000+((cp-0xD800)<<10)+(low-0xDC00);
                            ++i;
                        }
                    }
                }

                if constexpr(sizeof(CH)==sizeof(u8char))
                    out_count+=EncodeUTF8(cp,out+out_count);
                else
                    out_count+=EncodeUTF16(cp,out+out_count);
            }

            return out_count;
        }

        template<typename CH>
        inline int DecodeUTF32(const uint8 *data,const int byte_count,const bool little_endian,CH *out)
        {
            const int unit_count=byte_count>>2;
            int out_count=0;

            for(int i=0;i<unit_count;i++)
            {
                const uint32 cp=ReadU32(data+i*4,little_endian);

                if constexpr(sizeof(CH)==sizeof(u8char))
                    out_count+=EncodeUTF8(cp,out+out_count);
                else
                    out_count+=EncodeUTF16(cp,out+out_count);
            }

            return out_count;
        }

        template<typename CH>
        inline int DecodeUTF16ToBuffer(const uint8 *data,const int byte_count,const bool little_endian,CH *&out)
        {
            const int unit_count=byte_count>>1;

            out=nullptr;
            if(unit_count<=0)
                return 0;

            if constexpr(sizeof(CH)==sizeof(u8char))
            {
                if(unit_count>INT_MAX/3)
                    return -1;

                out=new u8char[size_t(unit_count)*3+1];
                const int count=DecodeUTF16<u8char>(data,byte_count,little_endian,out);
                out[count]=0;
                return count;
            }
            else
            {
                out=new u16char[size_t(unit_count)+1];
                const int count=DecodeUTF16<u16char>(data,byte_count,little_endian,out);
                out[count]=0;
                return count;
            }
        }

        template<typename CH>
        inline int DecodeUTF32ToBuffer(const uint8 *data,const int byte_count,const bool little_endian,CH *&out)
        {
            const int unit_count=byte_count>>2;

            out=nullptr;
            if(unit_count<=0)
                return 0;

            if constexpr(sizeof(CH)==sizeof(u8char))
            {
                if(unit_count>INT_MAX/4)
                    return -1;

                out=new u8char[size_t(unit_count)*4+1];
                const int count=DecodeUTF32<u8char>(data,byte_count,little_endian,out);
                out[count]=0;
                return count;
            }
            else
            {
                if(unit_count>INT_MAX/2)
                    return -1;

                out=new u16char[size_t(unit_count)*2+1];
                const int count=DecodeUTF32<u16char>(data,byte_count,little_endian,out);
                out[count]=0;
                return count;
            }
        }

        template<typename CH> struct MakeString
        {
            virtual void set(CH *str,const int count)=0;
            virtual void clear()=0;
        };

        template<typename CH,typename STR> struct MakeStringImpl:public MakeString<CH>
        {
            STR *hgl_string;

            MakeStringImpl(STR *s)
            {
                hgl_string=s;
            }

            void set(CH *str,const int count) override
            {
                hgl_string->fromString(str,count);
            }

            void clear() override
            {
                hgl_string->Clear();
            }
        };

        template<typename CH,typename STR> struct MakeStringSTD:public MakeString<CH>
        {
            STR *std_string;

            MakeStringSTD(STR *s)
            {
                std_string=s;
            }

            void set(CH *str,const int count) override
            {
                std_string->assign(str,count);
            }

            void clear() override
            {
                std_string->clear();
            }
        };

        using MakeAString   =MakeStringImpl<char,   AnsiString>;
        using MakeU8String  =MakeStringImpl<u8char, U8String>;
        using MakeU16String =MakeStringImpl<u16char,U16String>;
        using MakeWString   =MakeStringImpl<wchar_t,WideString>;

        using MakeStdString     =MakeStringSTD<char,    std::string>;
        using MakeStdU8String   =MakeStringSTD<u8char,  std::u8string>;
        using MakeStdU16String  =MakeStringSTD<u16char, std::u16string>;
        using MakeStdWString    =MakeStringSTD<wchar_t, std::wstring>;
    }

    /**
     * 加载一个原始文本块到U8String
     */
    int LoadStringFromText(MakeString<u8char> *make_string,const void *source_data,const int size,const CharSet &cs)
    {
        if(!make_string)
            return 0;

        make_string->clear();

        if(!source_data||size<=0)
            return 0;

        const uint8 *data=(const uint8 *)source_data;

        if(size>=3&&data[0]==0xEF&&data[1]==0xBB&&data[2]==0xBF)            //utf8
        {
            make_string->set((u8char *)(data+3),size-3);
            return size-3;
        }

        int bom_size=0;
        bool is_utf32=false;
        bool little_endian=false;

        if(size>=4&&data[0]==0xFF&&data[1]==0xFE&&data[2]==0&&data[3]==0)
        {
            bom_size=4;
            is_utf32=true;
            little_endian=true;
        }
        else
        if(size>=4&&data[0]==0&&data[1]==0&&data[2]==0xFE&&data[3]==0xFF)
        {
            bom_size=4;
            is_utf32=true;
            little_endian=false;
        }
        else
        if(size>=2&&data[0]==0xFF&&data[1]==0xFE)
        {
            bom_size=2;
            little_endian=true;
        }
        else
        if(size>=2&&data[0]==0xFE&&data[1]==0xFF)
        {
            bom_size=2;
            little_endian=false;
        }

        if(bom_size>0)
        {
            u8char *str=nullptr;
            const int count=is_utf32?DecodeUTF32ToBuffer<u8char>(data+bom_size,size-bom_size,little_endian,str)
                                    :DecodeUTF16ToBuffer<u8char>(data+bom_size,size-bom_size,little_endian,str);

            if(count<0)
                return 0;

            make_string->set(str,count);
            delete[] str;
            return count;
        }

        u8char *str=nullptr;
        const int char_count=to_utf8(cs,&str,(char *)data,size);

        if(char_count<=0||!str)
        {
            delete[] str;
            return 0;
        }

        make_string->set(str,char_count);
        delete[] str;
        return char_count;
    }

    /**
     * 加载一个原始文本块到U16String
     */
    int LoadStringFromText(MakeString<u16char> *make_string,const void *source_data,const int size,const CharSet &cs)
    {
        if(!make_string)
            return 0;

        make_string->clear();

        if(!source_data||size<=0)
            return 0;

        const uint8 *data=(const uint8 *)source_data;
        u16char *str=nullptr;
        int char_count=0;

        if(size>=4&&data[0]==0xFF&&data[1]==0xFE&&data[2]==0&&data[3]==0)
            char_count=DecodeUTF32ToBuffer<u16char>(data+4,size-4,true,str);
        else
        if(size>=4&&data[0]==0&&data[1]==0&&data[2]==0xFE&&data[3]==0xFF)
            char_count=DecodeUTF32ToBuffer<u16char>(data+4,size-4,false,str);
        else
        if(size>=2&&data[0]==0xFF&&data[1]==0xFE)
            char_count=DecodeUTF16ToBuffer<u16char>(data+2,size-2,true,str);
        else
        if(size>=2&&data[0]==0xFE&&data[1]==0xFF)
            char_count=DecodeUTF16ToBuffer<u16char>(data+2,size-2,false,str);
        else
        if(size>=3&&data[0]==0xEF&&data[1]==0xBB&&data[2]==0xBF)
            str=u8_to_u16((u8char *)(data+3),size-3,char_count);
        else
        if(cs==UTF8CharSet)
            str=u8_to_u16((u8char *)data,size,char_count);
        else
        if(cs==UTF16BECharSet||cs==UTF16LECharSet)
            char_count=DecodeUTF16ToBuffer<u16char>(data,size,cs==UTF16LECharSet,str);
        else
        {
            char_count=to_utf16(cs,&str,(char *)data,size);
            if(char_count<=0||!str)
            {
                delete[] str;
                return 0;
            }
        }

        if(char_count<0)
            return 0;

        make_string->set(str,char_count);
        delete[] str;
        return char_count;
    }

    int LoadStringFromText(U8String &full_text,const void *source_data,const int size,const CharSet &cs)
    {
        MakeU8String make_string(&full_text);

        return LoadStringFromText(&make_string,source_data,size,cs);
    }

    int LoadStringFromText(U16String &full_text,const void *source_data,const int size,const CharSet &cs)
    {
        MakeU16String make_string(&full_text);

        return LoadStringFromText(&make_string,source_data,size,cs);
    }

    template<typename T>
    int LoadStringFromTextFile(MakeString<T> *make_string,const OSString &filename,const CharSet &cs)
    {
        uchar *data=nullptr;

        const int size=(int)filesystem::LoadFileToMemory(filename,(void **)&data);

        if(!data)
        {
            make_string->clear();
            return(-1);
        }

        if(size<=0)
        {
            delete[] data;
            make_string->clear();
            return(0);
        }

        const int result=LoadStringFromText(make_string,data,size,cs);

        delete[] data;
        return result;
    }

    int LoadStringFromTextFile(U8String &str,const OSString &filename,const CharSet &cs)
    {
        MakeU8String make_string(&str);

        return LoadStringFromTextFile<u8char>(&make_string,filename,cs);
    }

    int LoadStringFromTextFile(U16String &str,const OSString &filename,const CharSet &cs)
    {
        MakeU16String make_string(&str);

        return LoadStringFromTextFile<u16char>(&make_string,filename,cs);
    }

    int LoadStringFromTextFile(std::string &str,const OSString &filename,const CharSet &cs)
    {
        U8String text;

        const int result=LoadStringFromTextFile(text,filename,cs);

        if(result>0)
            str.assign(reinterpret_cast<const char *>(text.c_str()),text.Length());
        else
            str.clear();

        return result;
    }

    int LoadStringFromTextFile(std::wstring &str,const OSString &filename,const CharSet &cs)
    {
        U16String text;

        const int result=LoadStringFromTextFile(text,filename,cs);

        if(result<=0)
        {
            str.clear();
            return result;
        }

#if HGL_OS == HGL_OS_Windows
        str.assign(text.c_str(),text.Length());
#else
        const U8String u8=to_u8(text.c_str(),text.Length());
        const WideString ws=to_wide<sizeof(wchar_t)>(ToOSString(u8));
        str.assign(ws.c_str(),ws.Length());
#endif//

        return (int)str.length();
    }

}//namespace hgl
