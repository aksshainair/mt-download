cmake_minimum_required(VERSION 3.15)
project(MTFD VERSION 1.0.0 LANGUAGES CXX)

# Set C++20 standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Enable warnings
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    add_compile_options(-Wall -Wextra -Wpedantic -O3)
endif()

# Find libcurl
find_package(CURL REQUIRED)

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)
include_directories(${CURL_INCLUDE_DIRS})

# Source files
set(SOURCES
    src/main.cpp
    src/DownloadManager.cpp
    src/Network/CurlClient.cpp
    src/IO/DiskWriter.cpp
)

# Create executable
add_executable(mtfd ${SOURCES})

# Link libraries
target_link_libraries(mtfd PRIVATE ${CURL_LIBRARIES})

# For M1 Mac, ensure proper threading support
find_package(Threads REQUIRED)
target_link_libraries(mtfd PRIVATE Threads::Threads)
