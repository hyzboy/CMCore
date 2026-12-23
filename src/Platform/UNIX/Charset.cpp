#include<hgl/Charset.h>
#include<hgl/Endian.h>
#include<hgl/type/Smart.h>

#include<iconv.h>
#include<errno.h>
#include<langinfo.h>
#include<limits.h>
#include<stdint.h>

namespace hgl
{
    namespace
    {
        template<typename T>
        int CharSetConv(T **out_buf,const CharSetName &out_charset,
                        const void *in_str,int in_str_size,const CharSetName &in_charset,
                        const size_t in_unit_size)
        {
            if(out_buf)
                *out_buf=nullptr;

            if(!out_buf||!out_charset||!*out_charset||!in_charset||!*in_charset||!in_str
             ||in_str_size==0||in_unit_size==0)
                return(-1);

            if(in_str_size<0)
            {
                if(in_unit_size==1)
                    in_str_size=int(strlen((const char *)in_str));
                else
                {
                    const size_t max_units=size_t(INT_MAX)/in_unit_size;
                    size_t units=0;
                    const unsigned char *p=(const unsigned char *)in_str;
                    bool found=false;

                    while(units<max_units)
                    {
                        bool is_zero=true;
                        for(size_t i=0;i<in_unit_size;i++)
                        {
                            if(p[units*in_unit_size+i]!=0)
                            {
                                is_zero=false;
                                break;
                            }
                        }
                        if(is_zero)
                        {
                            found=true;
                            break;
                        }
                        ++units;
                    }

                    if(!found&&units==max_units)
                        return(-1);

                    in_str_size=int(units);
                }
            }

            if(in_str_size<=0)
                return(-1);

            if(size_t(in_str_size)>SIZE_MAX/in_unit_size)
                return(-1);

            const size_t in_bytes=size_t(in_str_size)*in_unit_size;

            iconv_t cd=iconv_open(out_charset,in_charset);
            if(cd==(iconv_t)-1)
                return(-1);

            char *in_ptr=(char *)in_str;
            size_t in_left=in_bytes;

            if(in_bytes>(SIZE_MAX-4)/4)
            {
                iconv_close(cd);
                return(-1);
            }

            size_t capacity=in_bytes*4/sizeof(T)+4;
            AutoDeleteArray<T> out_buf_data(capacity);
            if(!out_buf_data.data())
            {
                iconv_close(cd);
                return(-1);
            }

            char *out_ptr=(char *)out_buf_data.data();
            size_t out_left=capacity*sizeof(T);

            while(in_left>0)
            {
                const size_t res=iconv(cd,&in_ptr,&in_left,&out_ptr,&out_left);

                if(res!=(size_t)-1)
                    break;

                if(errno==E2BIG)
                {
                    const size_t used=size_t(out_ptr-(char *)out_buf_data.data());
                    if(capacity>SIZE_MAX/2/sizeof(T))
                    {
                        iconv_close(cd);
                        return(-1);
                    }
                    capacity*=2;

                    AutoDeleteArray<T> grown(capacity);
                    if(!grown.data())
                    {
                        iconv_close(cd);
                        return(-1);
                    }

                    memcpy(grown.data(),out_buf_data.data(),used);
                    out_buf_data=std::move(grown);

                    out_ptr=(char *)out_buf_data.data()+used;
                    out_left=capacity*sizeof(T)-used;
                    continue;
                }

                if(errno==EILSEQ||errno==EINVAL)
                {
                    // Keep the historical best-effort behavior for malformed input.
                    const size_t skip=(in_left<in_unit_size)?in_left:in_unit_size;
                    in_ptr+=skip;
                    in_left-=skip;
                    continue;
                }

                iconv_close(cd);
                return(-1);
            }

            const size_t result=size_t((T *)out_ptr-out_buf_data.data());
            iconv_close(cd);

            if(result==0)
                return(0);

            if(result>size_t(INT_MAX))
                return(-1);

            T *result_buf=new T[result+1];
            if(!result_buf)
                return(-1);

            memcpy(result_buf,out_buf_data.data(),result*sizeof(T));
            result_buf[result]=0;
            *out_buf=result_buf;
            return(int(result));
        }
    }//namespace

    CharSet UTF8CharSet     (utf8_charset    );
    CharSet UTF16LECharSet  (utf16le_charset );
    CharSet UTF16BECharSet  (utf16be_charset );

    CharSet DefaultCharSet()
    {
        const char *codeset=nl_langinfo(CODESET);

        if(codeset&&*codeset)
        {
            CharSet cs;
            hgl::strcpy(cs.charset,sizeof(CharSetName),codeset);
            return cs;
        }

        return UTF8CharSet;
    }

    int get_utf16_length(const CharSet &cs,const void *src,const int src_size)
    {
        u16char *tmp=nullptr;
        const int len=to_utf16(cs,&tmp,src,src_size);
        delete[] tmp;
        return(len);
    }

    int to_utf16(const CharSet &cs,u16char **dst,const void *src,const int src_size)
    {
        return CharSetConv<u16char>(dst,endian::GetCharSet<u16char>(),src,src_size,cs.charset,1);
    }

    int to_utf16(const CharSet &cs,u16char *dst,const int dst_size,const void *src,const int src_size)
    {
        if(!dst||dst_size<=0)
            return(-1);

        u16char *tmp=nullptr;
        const int len=to_utf16(cs,&tmp,src,src_size);
        if(len<=0)
            return(len);

        const int copy_len=(len<dst_size)?len:dst_size-1;
        memcpy(dst,tmp,copy_len*sizeof(u16char));
        dst[copy_len]=0;
        delete[] tmp;
        return(copy_len);
    }

    int to_utf8(const CharSet &cs,u8char **dst,const void *src,const int src_size)
    {
        return CharSetConv<u8char>(dst,utf8_charset,src,src_size,cs.charset,1);
    }

    int utf16_to(const CharSet &cs,u8char **dst,const u16char *src,const int src_size)
    {
        return CharSetConv<u8char>(dst,cs.charset,src,src_size,endian::GetCharSet<u16char>(),sizeof(u16char));
    }

    int utf8_to(const CharSet &cs,u8char **dst,const u8char *src,const int src_size)
    {
        return CharSetConv<u8char>(dst,cs.charset,src,src_size,utf8_charset,1);
    }
}//namespace hgl
