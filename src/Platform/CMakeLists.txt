SET(CMCORE_PLATFORM_INCLUDE_PATH ${CMCORE_ROOT_INCLUDE_PATH}/hgl/platform)

## CPU 硬件信息
SET(CMCORE_PLATFORM_CPUINFO_HEADERS ${CMCORE_PLATFORM_INCLUDE_PATH}/CpuInfo.h
                                    ${CMCORE_PLATFORM_INCLUDE_PATH}/CpuX86Features.h
                                    ${CMCORE_PLATFORM_INCLUDE_PATH}/CpuARMFeatures.h
                                    ${CMCORE_PLATFORM_INCLUDE_PATH}/BigLittleDetector.h
                                    ${CMCORE_PLATFORM_INCLUDE_PATH}/CpuAffinity.h
                                    ${CMCORE_PLATFORM_INCLUDE_PATH}/MemoryAffinity.h)

IF(UNIX)
    STRING(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" CMCORE_PLATFORM_ARCH_LOWER)
    IF(CMCORE_PLATFORM_ARCH_LOWER MATCHES "^(x86_64|amd64|x64|x86|i[3-6]86)$")
        SET(CMCORE_PLATFORM_CPU_ARCH "X86")
ELSEIF(CMCORE_PLATFORM_ARCH_LOWER MATCHES "^(aarch64|arm64|armv.*|arm)$")
        SET(CMCORE_PLATFORM_CPU_ARCH "ARM")
    ELSE()
    MESSAGE(FATAL_ERROR "Unsupported UNIX processor architecture '${CMAKE_SYSTEM_PROCESSOR}' for CMPlatform CPU/affinity sources")
    ENDIF()

    # 根据处理器架构选择不同的CPU信息实现
    IF(APPLE)
        SET(CMCORE_PLATFORM_CPUINFO_SOURCES     Apple/CpuInfo_${CMCORE_PLATFORM_CPU_ARCH}.cpp)
    ELSE()
        SET(CMCORE_PLATFORM_CPUINFO_SOURCES     UNIX/CpuInfo_${CMCORE_PLATFORM_CPU_ARCH}.cpp)
    ENDIF()

    # CPU/Memory Affinity 亲合性支持
    SET(CMCORE_PLATFORM_AFFINITY_SOURCES    UNIX/CpuAffinity.cpp
                                            UNIX/MemoryAffinity.cpp)

    SET(CMCORE_PLATFORM_MMAP_SOURCES        Posix/MMapFile.cpp)

    SET(CMCORE_PLATFORM_FILE_SOURCES        UNIX/File.cpp
                                            UNIX/FileAccess.cpp
                                            UNIX/EnumFile.cpp)

    SET(CMCORE_PLATFORM_THREAD_SOURCES      UNIX/Time.cpp
                                            UNIX/CondVar.cpp
                                            UNIX/RWLock.cpp
                                            UNIX/Thread.cpp
                                            UNIX/Mutex.cpp)

    IF(ANDROID)
        SET(CMCORE_PLATFORM_APPLICATION_SOURCES ${CMCORE_PLATFORM_APPLICATION_SOURCES}
                                                Android/JNISupport.cpp
                                                Android/NativeActivitySupport.cpp)

        SET(CMCORE_PLATFORM_FILE_SOURCES        ${CMCORE_PLATFORM_FILE_SOURCES}
                                                Android/ProgramPath.cpp
                                                Android/AssetManage.cpp)

        SET(CMCORE_PLATFORM_THREAD_SOURCES      ${CMCORE_PLATFORM_THREAD_SOURCES}
                                                UNIX/Semaphore.cpp)

        # Android ARM CPU Affinity support
        IF(CMCORE_PLATFORM_CPU_ARCH STREQUAL "ARM")
            SET(CMCORE_PLATFORM_AFFINITY_SOURCES ${CMCORE_PLATFORM_AFFINITY_SOURCES}
                                                Android/CpuAffinityARM.cpp)
        ENDIF()
    ELSE()
        SET(CMCORE_PLATFORM_CHARSET_SOURCES     UNIX/Charset.cpp)
        SET(CMCORE_PLATFORM_SYSTEMINFO_SOURCES  UNIX/SystemInfo.cpp)

        IF(APPLE)
            SET(CMCORE_PLATFORM_THREAD_SOURCES  ${CMCORE_PLATFORM_THREAD_SOURCES}
                                                Apple/Semaphore.cpp)

            SET(CMCORE_PLATFORM_FILE_SOURCES    ${CMCORE_PLATFORM_FILE_SOURCES}
                                                Apple/ProgramPath.mm)

            # Apple ARM (iOS/macOS) CPU Affinity support
            IF(CMCORE_PLATFORM_CPU_ARCH STREQUAL "ARM")
                SET(CMCORE_PLATFORM_AFFINITY_SOURCES ${CMCORE_PLATFORM_AFFINITY_SOURCES}
                                                    Apple/CpuAffinityARM.cpp)
            ENDIF()
        ELSE()
            SET(CMCORE_PLATFORM_THREAD_SOURCES  ${CMCORE_PLATFORM_THREAD_SOURCES}
                                                UNIX/Semaphore.cpp)

            SET(CMCORE_PLATFORM_FILE_SOURCES    ${CMCORE_PLATFORM_FILE_SOURCES}
                                                UNIX/ProgramPath.cpp)
        ENDIF()
    ENDIF()

    SET(CMCORE_PLATFORM_PROCESS_SOURCES     UNIX/ProcessMutex.cpp
                                            UNIX/Process.cpp
                                            Posix/Pipe.cpp
                                            Posix/Fifo.cpp

                                            UNIX/Exit.cpp)

    SET(CMCORE_PLATFORM_MODULE_SOURCES      UNIX/ExternalModule.cpp)

    SET(CMCORE_PLATFORM_HAS_XCB             OFF)

    IF(NOT APPLE AND NOT ANDROID)
        OPTION(CMCORE_PLATFORM_ENABLE_XCB "Enable the optional XCB window backend on Linux" ON)
        IF(CMCORE_PLATFORM_ENABLE_XCB)
            FIND_PACKAGE(PkgConfig QUIET)
            IF(PKG_CONFIG_FOUND)
                PKG_CHECK_MODULES(XCB QUIET IMPORTED_TARGET xcb)
            ENDIF()
            IF(TARGET PkgConfig::XCB)
                SET(CMCORE_PLATFORM_HAS_XCB ON)
            ELSE()
                MESSAGE(FATAL_ERROR "XCB window backend is enabled (CMCORE_PLATFORM_ENABLE_XCB=ON) but xcb was not found. Install libxcb development files or configure with -DCMCORE_PLATFORM_ENABLE_XCB=OFF.")
            ENDIF()
        ELSE()
            MESSAGE(STATUS "CMCore: XCB window backend disabled at build time; native window creation is unavailable")
        ENDIF()
    ELSE()
        MESSAGE(STATUS "CMCore: native window backend disabled on this platform; WindowDisabled stub selected")
    ENDIF()

    IF(CMCORE_PLATFORM_HAS_XCB)
        SET(CMCORE_PLATFORM_WINDOW_HEADERS ${CMCORE_PLATFORM_WINDOW_HEADERS} UNIX/XCBWindow.h)
        SET(CMCORE_PLATFORM_WINDOW_SOURCES UNIX/XCBWindow.cpp)
    ELSE()
        SET(CMCORE_PLATFORM_WINDOW_SOURCES UNIX/WindowDisabled.cpp)
    ENDIF()

ENDIF()

IF(WIN32)
    # 包含两种实现：X86 和 ARM
    # 通过源文件内部的编译时宏来区分具体编译哪一个实现，避免在CMake中基于处理器字符串做选择。
    set(CMCORE_PLATFORM_CPUINFO_SOURCES     Win/CpuInfo_X86.cpp
                                            Win/CpuInfo_ARM.cpp)

    # CPU/Memory Affinity 亲合性支持
    SET(CMCORE_PLATFORM_AFFINITY_SOURCES    Win/CpuAffinity.cpp
                                            Win/MemoryAffinity.cpp)

    SET(CMCORE_PLATFORM_MMAP_SOURCES        Win/MMapFile.cpp)

    SET(CMCORE_PLATFORM_FILE_SOURCES        Win/File.cpp
                                            Win/FileAccess.cpp
                                            Win/EnumFile.cpp
                                            Win/EnumVolume.cpp
                                            Win/ProgramPath.cpp)

    SET(CMCORE_PLATFORM_CHARSET_SOURCES )

    SET(CMCORE_PLATFORM_SYSTEMINFO_SOURCES  Win/SystemInfo.cpp)

    SET(CMCORE_PLATFORM_THREAD_SOURCES
                                            Win/CondVar.cpp
                                            Win/RWLock.cpp
                                            Win/Semaphore.cpp
                                            Win/Thread.cpp
                                            Win/Mutex.cpp)

    SET(CMCORE_PLATFORM_PROCESS_SOURCES     Win/ProcessMutex.cpp
                                            Win/Pipe.cpp
                                            Win/Fifo.cpp)

    SET(CMCORE_PLATFORM_MODULE_SOURCES      Win/ExternalModule.cpp)

    SET(CMCORE_PLATFORM_DESKTOP_HEADERS     ${CMCORE_PLATFORM_INCLUDE_PATH}/DisplayMode.h
                                            ${CMCORE_PLATFORM_INCLUDE_PATH}/Desktop.h)

    SET(CMCORE_PLATFORM_DESKTOP_SOURCES     Win/Clipboard.cpp
                                            Win/Desktop.cpp
                                            Win/DisplayMode.cpp)

    SET(CMCORE_PLATFORM_WINDOW_HEADERS      ${CMCORE_PLATFORM_INCLUDE_PATH}/WinWindow.h
                                            ${CMCORE_PLATFORM_INCLUDE_PATH}/Window.h)

    SET(CMCORE_PLATFORM_WINDOW_SOURCES      Win/WinWindow.cpp
                                            Win/WinMessage.cpp
                                            Win/EnumWinFonts.cpp)
ENDIF(WIN32)

SET(CMCORE_PLATFORM_WINDOW_SOURCES ${CMCORE_PLATFORM_WINDOW_SOURCES} Window.cpp )

SET(CMCORE_PLATFORM_COMMON_SOURCES ${CMCORE_PLATFORM_INCLUDE_PATH}/PlatformLog.h
                                    PlatformLog.cpp
                                    ExternalModuleCommon.cpp
                                    EventDispatcher.cpp
                                    InputMapper.cpp
                                    ThreadFunc.cpp
                                    TimeCount.cpp)

SOURCE_GROUP("Platform\\Common\\Sources"       FILES ${CMCORE_PLATFORM_COMMON_SOURCES})
SOURCE_GROUP("Platform\\MMapFile\\Sources"      FILES ${CMCORE_PLATFORM_MMAP_SOURCES})
SOURCE_GROUP("Platform\\InputDevice\\Sources"   FILES ${CMCORE_PLATFORM_INPUTDEVICE_SOURCES})
SOURCE_GROUP("Platform\\Charset\\Sources"       FILES ${CMCORE_PLATFORM_CHARSET_SOURCES})
SOURCE_GROUP("Platform\\File\\Sources"          FILES ${CMCORE_PLATFORM_FILE_SOURCES})
SOURCE_GROUP("Platform\\SystemInfo\\Sources"    FILES ${CMCORE_PLATFORM_SYSTEMINFO_SOURCES})
SOURCE_GROUP("Platform\\Application\\Sources"   FILES ${CMCORE_PLATFORM_APPLICATION_SOURCES})
SOURCE_GROUP("Platform\\Thread\\Sources"        FILES ${CMCORE_PLATFORM_THREAD_SOURCES})
SOURCE_GROUP("Platform\\Process\\Sources"       FILES ${CMCORE_PLATFORM_PROCESS_SOURCES})
SOURCE_GROUP("Platform\\Time\\Sources"          FILES ${CMCORE_PLATFORM_TIME_SOURCES})
SOURCE_GROUP("Platform\\Desktop\\Headers"       FILES ${CMCORE_PLATFORM_DESKTOP_HEADERS})
SOURCE_GROUP("Platform\\Desktop\\Sources"       FILES ${CMCORE_PLATFORM_DESKTOP_SOURCES})
SOURCE_GROUP("Platform\\Window\\Headers"        FILES ${CMCORE_PLATFORM_WINDOW_HEADERS})
SOURCE_GROUP("Platform\\Window\\Sources"        FILES ${CMCORE_PLATFORM_WINDOW_SOURCES})

SOURCE_GROUP("Hardware\\CpuInfo\\Headers"       FILES ${CMCORE_PLATFORM_CPUINFO_HEADERS})
SOURCE_GROUP("Hardware\\CpuInfo\\Sources"       FILES ${CMCORE_PLATFORM_CPUINFO_SOURCES})
SOURCE_GROUP("Hardware\\Affinity\\Sources"      FILES ${CMCORE_PLATFORM_AFFINITY_SOURCES})

## Android 安卓平台
IF(ANDROID)
    SET(CMCORE_PLATFORM_ANDROID_HEADERS ${CMCORE_ROOT_INCLUDE_PATH}/hgl/platform/Android.h)
    SET(CMCORE_PLATFORM_ANDROID_SOURCES Android/AndroidVersion.cpp)

    SOURCE_GROUP("Android\\Headers" FILES ${CMCORE_PLATFORM_ANDROID_HEADERS})
    SOURCE_GROUP("Android\\Sources" FILES ${CMCORE_PLATFORM_ANDROID_SOURCES})
ENDIF(ANDROID)

OPTION(CM_PLATFORM_SOC OFF)

IF(CM_PLATFORM_SOC)

    SET(CMCORE_PLATFORM_SOC_HEADERS ${CMCORE_ROOT_INCLUDE_PATH}/hgl/platform/SOC.h)
    SET(CMCORE_PLATFORM_SOC_SOURCES SOC/SOC.cpp
                                    SOC/ARMCpuInfo.cpp)

    SOURCE_GROUP("SOC\\Headers" FILES ${CMCORE_PLATFORM_SOC_HEADERS})
    SOURCE_GROUP("SOC\\Sources" FILES ${CMCORE_PLATFORM_SOC_SOURCES})

ENDIF(CM_PLATFORM_SOC)

SET(CMCORE_PLATFORM_ALL_SOURCES ${CMCORE_PLATFORM_ALL_SOURCES}
                                ${CMCORE_PLATFORM_COMMON_SOURCES}
                                ${CMCORE_PLATFORM_FILE_SOURCES}
                                ${CMCORE_PLATFORM_MMAP_SOURCES}
                                ${CMCORE_PLATFORM_CHARSET_SOURCES}
                                ${CMCORE_PLATFORM_SYSTEMINFO_SOURCES}
                                ${CMCORE_PLATFORM_APPLICATION_SOURCES}
                                ${CMCORE_PLATFORM_THREAD_SOURCES}
                                ${CMCORE_PLATFORM_TIME_SOURCES}
                                ${CMCORE_PLATFORM_PROCESS_SOURCES}
                                ${CMCORE_PLATFORM_MODULE_SOURCES}
                                ${CMCORE_PLATFORM_INPUTDEVICE_SOURCES}
                                ${CMCORE_PLATFORM_WINDOW_HEADERS}
                                ${CMCORE_PLATFORM_WINDOW_SOURCES}

                                #${CMCORE_PLATFORM_DESKTOP_HEADERS}
                                #${CMCORE_PLATFORM_DESKTOP_SOURCES}

                                ${CMCORE_PLATFORM_CPUINFO_HEADERS}
                                ${CMCORE_PLATFORM_CPUINFO_SOURCES}
                                ${CMCORE_PLATFORM_AFFINITY_SOURCES}
                                ${CMCORE_PLATFORM_ANDROID_HEADERS}
                                ${CMCORE_PLATFORM_ANDROID_SOURCES}
                                ${CMCORE_PLATFORM_SOC_HEADERS}
                                ${CMCORE_PLATFORM_SOC_SOURCES}
)

add_cm_library(CMPlatform "CM" ${CMCORE_ROOT_INCLUDE_PATH} ${CMCORE_PLATFORM_ALL_SOURCES})

IF(UNIX)
    FIND_PACKAGE(Threads REQUIRED)
    TARGET_LINK_LIBRARIES(CMPlatform PRIVATE Threads::Threads ${CMAKE_DL_LIBS})

    IF(CMCORE_PLATFORM_HAS_XCB)
        TARGET_LINK_LIBRARIES(CMPlatform PRIVATE PkgConfig::XCB)
        TARGET_COMPILE_DEFINITIONS(CMPlatform PRIVATE CMCORE_PLATFORM_HAS_XCB=1)
    ENDIF()

    FIND_PACKAGE(PkgConfig QUIET)
    IF(PKG_CONFIG_FOUND)
        PKG_CHECK_MODULES(NUMA QUIET IMPORTED_TARGET numa)
    ENDIF()
    IF(TARGET PkgConfig::NUMA)
        TARGET_LINK_LIBRARIES(CMPlatform PRIVATE PkgConfig::NUMA)
        TARGET_COMPILE_DEFINITIONS(CMPlatform PRIVATE HGL_PLATFORM_HAVE_NUMA=1)
        MESSAGE(STATUS "CMCore: libnuma found, NUMA memory affinity enabled")
    ELSE()
        MESSAGE(STATUS "CMCore: libnuma not found, NUMA memory affinity disabled")
    ENDIF()
ENDIF(UNIX)

target_link_libraries(CMCore PUBLIC CMPlatform)
