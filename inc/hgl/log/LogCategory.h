#pragma once

#include<hgl/type/String.h>
#include<hgl/log/LogLevel.h>

namespace hgl::logger
{
    using LogCategoryId=uint32;
    using LogOutputterId=uint32;
    using ObjectLoggerId=uint64;

    constexpr LogCategoryId InvalidLogCategoryId=0;
    constexpr LogOutputterId InvalidLogOutputterId=0;
    constexpr ObjectLoggerId InvalidObjectLoggerId=0;

    LogCategoryId RegisterLogCategory(const OSString &,LogLevel);
    LogCategoryId FindLogCategory(const OSString &);

    /// 反向查询：按类别 ID 取回可读类别名（供 DebugBridge 字典下发）
    bool GetLogCategoryName(LogCategoryId,OSString &out);
    int  GetLogCategoryCount();
    bool GetLogCategoryByIndex(int index,LogCategoryId &id,OSString &out);
    bool SetLogCategoryLevel(LogCategoryId,LogLevel);
    bool SetLogCategoryOutputterLevel(LogCategoryId,LogOutputterId,LogLevel);
    bool ClearLogCategoryOutputterLevel(LogCategoryId,LogOutputterId);

    LogOutputterId FindLogOutputter(const OSString &);
    bool SetLogOutputterLevel(LogOutputterId,LogLevel);

    bool IsLogEnabled(LogCategoryId,LogLevel);
    bool IsLogEnabledForOutputter(LogCategoryId,LogOutputterId,LogLevel);
}//namespace hgl::logger
