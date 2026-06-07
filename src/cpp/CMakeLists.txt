cmake_minimum_required(VERSION 3.20)
project(Drisa C CXX)

set(CMAKE_CXX_STANDARD 17)

# Raylib
set(RAYLIB_DIR "${CMAKE_SOURCE_DIR}/deps/raylib-5.0_win64_msvc16")

# drisa.exe - tray app (no raylib)
add_executable(drisa main.cpp)
target_include_directories(drisa PRIVATE deps)
target_link_libraries(drisa
    user32 gdi32 shell32 ole32 oleaut32 uuid winmm advapi32
    Mmdevapi Avrt winhttp ws2_32
)
target_compile_definitions(drisa PRIVATE UNICODE _UNICODE)
set_target_properties(drisa PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS")

# drisa_world.exe - 3D world (with raylib, no windows.h conflicts)
add_executable(drisa_world drisa_world.cpp)
target_include_directories(drisa_world PRIVATE "${RAYLIB_DIR}/include")
target_link_libraries(drisa_world
    "${RAYLIB_DIR}/lib/raylib.lib"
    winmm gdi32 opengl32 shell32 ole32 oleaut32 uuid user32
    Mmdevapi Avrt winhttp ws2_32
)
target_compile_definitions(drisa_world PRIVATE UNICODE _UNICODE)
set_target_properties(drisa_world PROPERTIES LINK_FLAGS "/SUBSYSTEM:WINDOWS")

# Copy raylib.dll
add_custom_command(TARGET drisa_world POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${RAYLIB_DIR}/lib/raylib.dll"
        $<TARGET_FILE_DIR:drisa_world>
)
