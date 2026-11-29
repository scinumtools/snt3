cmake_minimum_required(VERSION 3.22)

project(snt_mat_consumer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(snt CONFIG REQUIRED)

add_executable(snt-mat-consumer main.cpp)
target_link_libraries(snt-mat-consumer PRIVATE snt-mat)
