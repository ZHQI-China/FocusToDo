cmake_minimum_required(VERSION 3.16)
project(FocusToDo LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 设置编译输出目录
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG ${CMAKE_SOURCE_DIR}/out/bin/debug)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE ${CMAKE_SOURCE_DIR}/out/bin/release)

# 核心业务代码 (双端共用)
file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_SOURCE_DIR}/src/core/*.cpp)
file(GLOB_RECURSE CORE_HEADERS CONFIGURE_DEPENDS
    ${CMAKE_SOURCE_DIR}/src/core/*.h)


# ==========================================
# 针对不同平台的环境及依赖配置
# ==========================================
if(WIN32)
    enable_language(RC)
    set(WINDOWS_RESOURCES
        ${CMAKE_SOURCE_DIR}/data/icons/focustodo.rc)
    # 显式指定 UTF-8 源文件和执行字符集（关闭 Beta UTF-8 后必须）
    add_compile_options(/utf-8)
    # ---------------- Windows 专属配置 (保持你原本的设定不变) ----------------
    set(THIRD_PARTIES_PATH          "${CMAKE_CURRENT_LIST_DIR}/3rd_parties/")
    set(IMGUI_PATH                  "${THIRD_PARTIES_PATH}/Imgui_dx11")



    include_directories(
        ${CMAKE_SOURCE_DIR}/src/core
        ${THIRD_PARTIES_PATH}/spdlog/include
        ${THIRD_PARTIES_PATH}/nlohmann_json/include
        ${IMGUI_PATH}

    )
    

    file(GLOB_RECURSE IMGUI_SOURCES ${IMGUI_PATH}/*.cpp)
    file(GLOB_RECURSE IMGUI_HEADERS ${IMGUI_PATH}/*.h)


else()
    # ---------------- Ubuntu (Linux) 专属配置 ----------------
    # 寻找系统安装的通用依赖包
    find_package(spdlog REQUIRED)
    find_package(nlohmann_json REQUIRED)


    # Ubuntu 下的 ImGui 路径 (假设你把官方 GLFW+OpenGL 的 imgui 放在了源文件目录，如你测试代码所示)
    set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/imgui)
    file(GLOB IMGUI_SOURCES 
        "${IMGUI_DIR}/*.cpp"
        "${IMGUI_DIR}/backends/imgui_impl_glfw.cpp"
        "${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp"
    )

    include_directories(
        ${CMAKE_SOURCE_DIR}/src/core
        ${IMGUI_DIR}
        ${IMGUI_DIR}/backends

    )
endif()


# ==========================================
# 包含子项目
# ==========================================
add_subdirectory ("src/test")

# ==========================================
# 主程序
# ==========================================
add_executable(FocusToDo
    src/main.cpp
    ${CORE_SOURCES}
    ${CORE_HEADERS}
    ${IMGUI_SOURCES}
    ${WINDOWS_RESOURCES}

)

add_custom_command(
    TARGET FocusToDo POST_BUILD
    COMMAND ${CMAKE_COMMAND}
        "-DSOURCE=${CMAKE_SOURCE_DIR}/data/preload_zh_characters.txt"
        "-DDESTINATION=$<TARGET_FILE_DIR:FocusToDo>/data/preload_zh_characters.txt"
        -P "${CMAKE_SOURCE_DIR}/cmake/ensure_preload_characters.cmake"
    VERBATIM
)

# 部分中文 MSVC 环境下 Ninja 无法正确解析 /showIncludes 输出。
# 显式声明核心头文件依赖，避免只重编译实现文件后产生类布局不一致。
set_source_files_properties(
    src/main.cpp
    ${CORE_SOURCES}
    PROPERTIES OBJECT_DEPENDS "${CORE_HEADERS}"
)


# ==========================================
# 链接库配置 (分发)
# ==========================================
if(WIN32)
    set_target_properties(FocusToDo PROPERTIES WIN32_EXECUTABLE TRUE)
    target_link_libraries(FocusToDo PRIVATE d3d11 dxgi dcomp dwmapi shell32)
else()
    target_link_libraries(FocusToDo PRIVATE spdlog::spdlog nlohmann_json::nlohmann_json)
endif()
