# melonDS-netplay-tool: headless determinism checks and measurements for rollback netplay

find_package(Threads REQUIRED)

add_executable(melonDS-netplay-tool
    NetplayTool.cpp
    OnlineTest.cpp
    OpenGLPicture.cpp
    HeadlessPlatform.cpp
)

target_link_libraries(melonDS-netplay-tool PRIVATE rollback-netplay core Threads::Threads)

# --opengl: the shown console's OpenGL picture, drawn without a window
if (ENABLE_OGLRENDERER AND UNIX AND NOT APPLE)
    find_library(NETPLAY_TOOL_EGL EGL)
endif()
if (NETPLAY_TOOL_EGL)
    target_sources(melonDS-netplay-tool PRIVATE
        ${CMAKE_SOURCE_DIR}/src/frontend/glad/glad.c
        ${CMAKE_SOURCE_DIR}/src/frontend/glad/glad_egl.c)
    target_compile_definitions(melonDS-netplay-tool PRIVATE NETPLAY_TOOL_OPENGL)
    target_link_libraries(melonDS-netplay-tool PRIVATE ${NETPLAY_TOOL_EGL} ${CMAKE_DL_LIBS})
endif()
