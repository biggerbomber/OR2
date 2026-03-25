# CMake minimum version
cmake_minimum_required(VERSION 3.10)

# Project name
project(TSP)

# Set the C standard
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED True)

# Add the source files
set(SRC_DIR "${CMAKE_SOURCE_DIR}/src")
file(GLOB SOURCES "${SRC_DIR}/*.c")

# Include the header files directory
include_directories("${SRC_DIR}")

# Add the executable
add_executable(${PROJECT_NAME} ${SOURCES})

# --- NEW: Activate compiler warnings based on platform ---
if(MSVC)
    # Windows/MSVC warnings
    # /W4 is the recommended high-warning level (equivalent to -Wall -Wextra)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4)
else()
    # Linux/GCC/Clang warnings
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -pedantic -Werror)
endif()

# Link math library on non-Windows platforms
if(NOT MSVC)
    target_link_libraries(${PROJECT_NAME} PRIVATE m)
endif()