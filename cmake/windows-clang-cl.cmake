set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

set(TAPEMASTER_WINDOWS_SDK "$ENV{TAPEMASTER_WINDOWS_SDK}" CACHE PATH "xwin splat directory")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES TAPEMASTER_WINDOWS_SDK)
if(NOT EXISTS "${TAPEMASTER_WINDOWS_SDK}/crt/include/vcruntime.h")
    message(FATAL_ERROR "Set TAPEMASTER_WINDOWS_SDK to an xwin splat directory for x86-64.")
endif()

set(CMAKE_C_COMPILER clang-cl)
set(CMAKE_CXX_COMPILER clang-cl)
set(CMAKE_C_COMPILER_TARGET x86_64-pc-windows-msvc)
set(CMAKE_CXX_COMPILER_TARGET x86_64-pc-windows-msvc)
set(CMAKE_LINKER lld-link)
set(CMAKE_AR llvm-lib)
set(CMAKE_RC_COMPILER llvm-rc)
set(CMAKE_MT llvm-mt)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_TRY_COMPILE_CONFIGURATION Release)

foreach(directory IN ITEMS crt/include sdk/include/ucrt sdk/include/um sdk/include/shared
                           sdk/include/winrt sdk/include/cppwinrt)
    string(APPEND CMAKE_C_FLAGS_INIT " /imsvc\"${TAPEMASTER_WINDOWS_SDK}/${directory}\"")
    string(APPEND CMAKE_CXX_FLAGS_INIT " /imsvc\"${TAPEMASTER_WINDOWS_SDK}/${directory}\"")
    string(APPEND CMAKE_RC_FLAGS_INIT " /I\"${TAPEMASTER_WINDOWS_SDK}/${directory}\"")
endforeach()

foreach(directory IN ITEMS crt/lib/x86_64 sdk/lib/ucrt/x86_64 sdk/lib/um/x86_64)
    foreach(target_type IN ITEMS EXE SHARED MODULE)
        string(APPEND CMAKE_${target_type}_LINKER_FLAGS_INIT
               " /libpath:\"${TAPEMASTER_WINDOWS_SDK}/${directory}\"")
    endforeach()
endforeach()
