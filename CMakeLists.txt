cmake_minimum_required(VERSION 3.20)
project(esp_ff LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# تفعيل MASM صراحة باش CMake يخلق custom build rule لملف .asm
enable_language(ASM_MASM)

include(FetchContent)

# imgui — docking branch (for backends)
FetchContent_Declare(imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        docking
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(imgui)

# minhook — master (has CMakeLists at root)
FetchContent_Declare(minhook
    GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git
    GIT_TAG        master
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(minhook)

# imgui has no library CMakeLists — build as static lib manually
add_library(imgui_lib STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
)
target_include_directories(imgui_lib PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(imgui_lib PUBLIC d3d11 dxgi)

add_executable(esp_ff WIN32
    src/main.cpp
    src/memory.cpp
    src/overlay.cpp
    src/esp.cpp
    src/pattern.cpp
    src/resolver.cpp
    src/auto_resolver.cpp
    src/selfheal.cpp
    src/offsets_cache.cpp
    src/syscalls.cpp
    src/syscalls.asm
    src/kernel_stealth.cpp
    src/dwm_hide.cpp
    src/input_inject.cpp
    src/aimbot.cpp
    src/stealth.cpp
)

if (MSVC)
    target_compile_definitions(esp_ff PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    
    target_compile_options(esp_ff PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:/O2 /Oi /Gy /GS- /permissive- /Zc:__cplusplus /wd4244 /wd4267>
    )
    
    target_link_options(esp_ff PRIVATE
        /SUBSYSTEM:WINDOWS /ENTRY:wWinMainCRTStartup /DYNAMICBASE /NXCOMPAT
    )

    # إصلاح خطأ MASM A1000 (فولدر src ما كيتخلقش أوتوماتيكيا)
    add_custom_target(make_asm_dir ALL
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/esp_ff.dir/$<CONFIG>/src"
    )
    add_dependencies(esp_ff make_asm_dir)
endif()

# إجبار CMake يعرف بلي هاد الملف هو MASM
set_source_files_properties(src/syscalls.asm PROPERTIES LANGUAGE ASM_MASM)

target_include_directories(esp_ff PRIVATE src)

target_link_libraries(esp_ff PRIVATE
    imgui_lib
    minhook
    d3d11
    dxgi
    d3dcompiler
    dwmapi
    user32
    gdi32
    shell32
)
