cmake_minimum_required(VERSION 3.24)
project(CoShell LANGUAGES CXX)
# Implementation headers share the entry point's translation unit.
file(GLOB_RECURSE module_headers CONFIGURE_DEPENDS src/*.h src/*.inl)
set(coshell_sources src/main.cpp ${module_headers} tests/bench.h
    resources/settings.rc resources/CoShell.manifest)
add_executable(CoShell WIN32 ${coshell_sources})
target_include_directories(CoShell PRIVATE vendor)
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${coshell_sources})
target_compile_features(CoShell PRIVATE cxx_std_20)
target_compile_definitions(CoShell PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(CoShell PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/utf-8;/W4;/permissive->")
target_link_libraries(CoShell PRIVATE comctl32 shell32 ole32 oleaut32 user32 gdi32 dwmapi psapi uuid comdlg32 advapi32 shcore propsys gdiplus powrprof wtsapi32 taskschd bcrypt)
set_property(TARGET CoShell PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
