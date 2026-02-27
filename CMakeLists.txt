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

if(NOT MSVC)
    target_link_libraries(${PROJECT_NAME} PRIVATE m)
endif()