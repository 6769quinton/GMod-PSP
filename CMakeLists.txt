cmake_minimum_required(VERSION 3.16)
project(GModPSP LANGUAGES C CXX ASM)

# PSP toolchain setup
set(CMAKE_SYSTEM_NAME PSP)
set(CMAKE_SYSTEM_VERSION 1)

# Find pspdev
if(NOT DEFINED ENV{PSPDEV})
    message(FATAL_ERROR "PSPDEV environment variable not set. Source pspdev environment or install pspdev.")
endif()

set(PSPDEV $ENV{PSPDEV})
set(CMAKE_FIND_ROOT_PATH ${PSPDEV})

# Compiler flags for PSP
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -G0 -O2 -Wall -Wextra -ffast-math -fno-exceptions -fno-rtti -mno-abicalls -fno-pic -mlong32")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -G0 -O2 -Wall -Wextra -ffast-math -fno-exceptions -fno-rtti -mno-abicalls -fno-pic -mlong32")
set(CMAKE_ASM_FLAGS "${CMAKE_ASM_FLAGS} -G0")

# PSP-specific flags
add_compile_definitions(_PSP_FW_VERSION=660)
add_compile_definitions(PSP)

# Linker flags
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -Wl,-z,max-page-size=4096 -specs=psp.specs")

# Include directories
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include ${PSPDEV}/include)

# Source files
file(GLOB_RECURSE SOURCES "src/*.c" "src/*.cpp" "src/*.S")

# Create executable
add_executable(GModPSP ${SOURCES})

# Link PSP libraries
target_link_libraries(GModPSP pspgu pspctrl pspdisplay pspge pspkernel pspdebug pspower pspaudio pspaudiolib pspvfpu m c)

# Create EBOOT.PBP
set(PSP_EBOOT_TITLE "GMod-PSP")
set(PSP_EBOOT_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/icon0.png")
set(PSP_EBOOT_PIC1 "${CMAKE_CURRENT_SOURCE_DIR}/assets/pic1.png")
set(PSP_EBOOT_SND0 "${CMAKE_CURRENT_SOURCE_DIR}/assets/snd0.at3")

# Custom target to create EBOOT.PBP using psp-fixup-imports and psp-strip
add_custom_command(TARGET GModPSP POST_BUILD
    COMMAND ${PSPDEV}/bin/psp-fixup-imports GModPSP
    COMMAND ${PSPDEV}/bin/psp-strip GModPSP -o GModPSP_stripped
    COMMAND ${PSPDEV}/bin/mksfoex "${PSP_EBOOT_TITLE}" PARAM.SFO
    COMMAND ${PSPDEV}/bin/pack-pbp EBOOT.PBP PARAM.SFO
        "${PSP_EBOOT_ICON}"
        NULL
        "${PSP_EBOOT_PIC1}"
        NULL
        "${PSP_EBOOT_SND0}"
        NULL
        GModPSP_stripped
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    COMMENT "Creating EBOOT.PBP"
)

# Default build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
