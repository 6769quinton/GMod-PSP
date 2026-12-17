cmake_minimum_required(VERSION 3.16)
project(GModPSP LANGUAGES C)

# Source files
file(GLOB SOURCES "src/*.c")

# Create executable
add_executable(GModPSP ${SOURCES})

# Link PSP libraries
target_link_libraries(GModPSP pspgu pspctrl pspdisplay pspge pspkernel pspdebug pspower pspaudio pspaudiolib pspvfpu m c)

# Include directories
target_include_directories(GModPSP PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Create EBOOT.PBP using pspdev's CreatePBP.cmake macro
include("${PSPDEV}/psp/share/CreatePBP.cmake")
create_pbp_file(
    TARGET GModPSP
    TITLE "GMod-PSP"
    ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon0.png"
    BACKGROUND_PATH "${CMAKE_CURRENT_SOURCE_DIR}/assets/pic1.png"
    MUSIC_PATH "${CMAKE_CURRENT_SOURCE_DIR}/assets/snd0.at3"
)

# Default build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
