cmake_minimum_required(VERSION 3.16)
project(DataForgeX CXX ASM)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Add pthread support for threading
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O2 -Wall -Wextra -no-pie -pthread")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -no-pie -pthread")

# Find Packages
find_package(Threads REQUIRED)

# Assert that we are on x86_64
if(NOT CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64" AND NOT CMAKE_SYSTEM_PROCESSOR MATCHES "AMD64")
    message(WARNING "DataForgeX assembly modules require x86_64 architecture.")
endif()

# Assembly Support (NASM)
enable_language(ASM_NASM)
if(WIN32)
    set(CMAKE_ASM_NASM_FLAGS "${CMAKE_ASM_NASM_FLAGS} -f win64")
else()
    set(CMAKE_ASM_NASM_FLAGS "${CMAKE_ASM_NASM_FLAGS} -f elf64")
endif()

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/backend)
include_directories(${CMAKE_SOURCE_DIR}/asm)

# Source files
set(ASM_SOURCES
    asm/wiper.asm
    asm/recovery.asm
)

set(CPP_SOURCES
    main.cpp
    backend/backend.cpp
    backend/server.cpp
)

# Create executable
add_executable(DataForgeX 
    ${ASM_SOURCES}
    ${CPP_SOURCES}
)

# Link libraries
target_link_libraries(DataForgeX
    Threads::Threads
)

if(WIN32)
    target_link_libraries(DataForgeX ws2_32 comdlg32)
else()
    target_link_libraries(DataForgeX m dl)
endif()

# Post-build message
add_custom_command(TARGET DataForgeX POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E echo "✓ DataForgeX built successfully!"
    COMMAND ${CMAKE_COMMAND} -E echo "Run with: ./DataForgeX"
)
