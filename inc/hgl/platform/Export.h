#pragma once

#if defined(_WIN32)
    #define HGL_API_EXPORT __declspec(dllexport)
    #define HGL_API_IMPORT __declspec(dllimport)
#elif defined(__GNUC__) || defined(__clang__)
    #define HGL_API_EXPORT __attribute__((visibility("default")))
    #define HGL_API_IMPORT __attribute__((visibility("default")))
#else
    #define HGL_API_EXPORT
    #define HGL_API_IMPORT
#endif
