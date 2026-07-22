# 收集当前目录下的所有 .cpp 文件
file(GLOB TEST_SOURCES "*.cpp")

# 遍历每个源文件并生成对应的可执行文件
foreach(CPP_FILE IN LISTS TEST_SOURCES)
    # 提取目标名称（去掉 .cpp 后缀）
    get_filename_component(CPP_FILE_NAME ${CPP_FILE} NAME_WE)

    # 添加可执行文件目标
    # (如果 IMGUI_HEADERS 在 Linux 下为空，CMake 会自动忽略，不会报错)
    add_executable(${CPP_FILE_NAME} 
        ${CPP_FILE}
        ${IMGUI_SOURCES}
        ${IMGUI_HEADERS} 
    )

    if(CPP_FILE_NAME STREQUAL "test02-node_status")
        target_sources(${CPP_FILE_NAME} PRIVATE
            ${CMAKE_SOURCE_DIR}/src/core/service/node_service.cpp
            ${CMAKE_SOURCE_DIR}/src/core/service/timeline_service.cpp)
        set_source_files_properties(
            ${CMAKE_SOURCE_DIR}/src/core/service/node_service.cpp
            ${CMAKE_SOURCE_DIR}/src/core/service/timeline_service.cpp
            PROPERTIES OBJECT_DEPENDS "${CORE_HEADERS}")
    endif()

    if(CPP_FILE_NAME STREQUAL "test03-settings")
        target_sources(${CPP_FILE_NAME} PRIVATE
            ${CMAKE_SOURCE_DIR}/src/core/storage/json_repository.cpp
            ${CMAKE_SOURCE_DIR}/src/core/storage/font_character_repository.cpp)
        set_source_files_properties(
            ${CMAKE_SOURCE_DIR}/src/core/storage/json_repository.cpp
            ${CMAKE_SOURCE_DIR}/src/core/storage/font_character_repository.cpp
            PROPERTIES OBJECT_DEPENDS "${CORE_HEADERS}")
    endif()

    if(WIN32)
        target_link_libraries(${CPP_FILE_NAME} PRIVATE d3d11 dxgi)

        if(CPP_FILE_NAME STREQUAL "test01-imgui_window")
            set_target_properties(${CPP_FILE_NAME} PROPERTIES WIN32_EXECUTABLE TRUE)
            target_link_libraries(${CPP_FILE_NAME} PRIVATE dcomp dwmapi)
        endif()
    endif()
endforeach()
