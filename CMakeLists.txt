# CMake minimum version
cmake_minimum_required(VERSION 3.10)

# Project name
project(TSP C CXX)

# Set the C/C++ standard
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED True)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# --- CPLEX CONFIGURATION ---
# Define CPLEX paths based on your installation
set(CPLEX_ROOT_DIR "/opt/ibm/ILOG/CPLEX_Studio2212/cplex")
set(CPLEX_INCLUDE_DIR "${CPLEX_ROOT_DIR}/include")
set(CPLEX_LIB_DIR "${CPLEX_ROOT_DIR}/lib/x86-64_linux/static_pic")

# Check if CPLEX paths exist
if(NOT EXISTS "${CPLEX_INCLUDE_DIR}")
    message(FATAL_ERROR "CPLEX include directory not found: ${CPLEX_INCLUDE_DIR}")
endif()
if(NOT EXISTS "${CPLEX_LIB_DIR}")
    message(FATAL_ERROR "CPLEX library directory not found: ${CPLEX_LIB_DIR}")
endif()

# Find the CPLEX library
find_library(CPLEX_LIBRARY
    NAMES cplex
    PATHS "${CPLEX_LIB_DIR}"
    NO_DEFAULT_PATH
)

if(NOT CPLEX_LIBRARY)
    message(FATAL_ERROR "libcplex.a not found in ${CPLEX_LIB_DIR}")
endif()

# --- HEXALY CONFIGURATION ---
set(HEXALY_ROOT_DIR "/opt/hexaly_14_5")
set(HEXALY_INCLUDE_DIR "${HEXALY_ROOT_DIR}/include")
set(HEXALY_LIB_DIR "${HEXALY_ROOT_DIR}/bin")

if(NOT EXISTS "${HEXALY_INCLUDE_DIR}")
    message(FATAL_ERROR "Hexaly include directory not found: ${HEXALY_INCLUDE_DIR}")
endif()

find_library(HEXALY_LIBRARY
    NAMES hexaly145
    PATHS "${HEXALY_LIB_DIR}"
    NO_DEFAULT_PATH
)

if(NOT HEXALY_LIBRARY)
    message(FATAL_ERROR "Hexaly library not found in ${HEXALY_LIB_DIR}")
endif()

# Add the source files
set(SRC_DIR "${CMAKE_SOURCE_DIR}/src")
file(GLOB SOURCES CONFIGURE_DEPENDS "${SRC_DIR}/*.c" "${SRC_DIR}/*.cpp")

# Include the header files directory
include_directories("${SRC_DIR}")
include_directories("${CPLEX_INCLUDE_DIR}")
include_directories("${HEXALY_INCLUDE_DIR}")

# Add the executable
add_executable(${PROJECT_NAME} ${SOURCES})

# Link CPLEX, Hexaly and required system libraries
target_link_libraries(${PROJECT_NAME} PRIVATE 
    ${CPLEX_LIBRARY}
    ${HEXALY_LIBRARY}
    pthread
    m
    dl
)

# --- NEW: Activate compiler warnings based on platform ---
if(MSVC)
    # Windows/MSVC warnings
    # /W4 is the recommended high-warning level (equivalent to -Wall -Wextra)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4)
else()
    # Linux/GCC/Clang warnings
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -pedantic)
    # Note: Removed -Werror for now as CPLEX headers might trigger some warnings
endif()


if(CMAKE_BUILD_TYPE STREQUAL "Release")
    if(MSVC)
        # Enable Link Time Code Generation for MSVC in Release mode
        target_compile_options(${PROJECT_NAME} PRIVATE /GL)
        target_link_options(${PROJECT_NAME} PRIVATE /LTCG)
    else()
        # Enable Link Time Optimization for GCC/Clang in Release mode
        target_compile_options(${PROJECT_NAME} PRIVATE -flto -O3 -ffast-math)
        target_link_options(${PROJECT_NAME} PRIVATE -flto)
    endif()
endif()
