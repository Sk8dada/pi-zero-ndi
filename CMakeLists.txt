cmake_minimum_required(VERSION 3.16)
project(rpicam-ndi VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find required packages
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBCAMERA REQUIRED libcamera)

# NDI SDK v6 path - headers are in /usr/local/include
set(NDI_SDK_PATH "/usr/local/include" CACHE PATH "Path to NDI SDK")

# Include directories
include_directories(
    ${LIBCAMERA_INCLUDE_DIRS}
    ${NDI_SDK_PATH}
)

# Link directories
link_directories(
    ${LIBCAMERA_LIBRARY_DIRS}
)

# Source files
add_executable(rpicam-ndi
    src/main.cpp
)

# Link libraries
target_link_libraries(rpicam-ndi
    ${LIBCAMERA_LIBRARIES}
    ndi
    pthread
)

# Install target
install(TARGETS rpicam-ndi DESTINATION /usr/local/bin)
install(FILES config.ini.example DESTINATION /etc/rpicam-ndi RENAME config.ini.example)
