cmake_minimum_required(VERSION 3.0)
project(mymuduo)

# 启用 C++17 标准
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# 给编译器(g++)加点 BUFF（编译选项）
# -g 开启调试模式（以后可以用 GDB 找 bug）
# -pthread 开启多线程支持
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -pthread")

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/src)

aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/src SRC_LIST)

add_library(mymuduo SHARED ${SRC_LIST})