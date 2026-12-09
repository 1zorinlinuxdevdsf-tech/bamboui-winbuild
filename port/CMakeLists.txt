# BamboUI porter: a separate project.
#
# It translates UI markup/styles into BamboUI Element code. It does not link
# against, include from, or modify the BamboUI core: the only shared thing is
# the dependency-free JSON reader in ../src/json/json.hpp.
#
#   cmake -S port -B port/build
#   cmake --build port/build
#   port/build/bui --port --web --to --native port/examples/button/index.html

cmake_minimum_required(VERSION 3.22)
project(BamboUIPort VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(bui
    src/registry.cpp
    src/values.cpp
    src/css.cpp
    src/html.cpp
    src/cascade.cpp
    src/pipeline.cpp
    src/emit.cpp
    cli/main.cpp)

target_include_directories(bui PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../src)

target_compile_definitions(bui PRIVATE
    BAMBOO_PORT_REGISTRY="${CMAKE_CURRENT_SOURCE_DIR}/registry"
    BAMBOO_PORT_VERSION="${PROJECT_VERSION}")

if(MSVC)
    target_compile_options(bui PRIVATE /W4)
else()
    target_compile_options(bui PRIVATE -Wall -Wextra)
endif()
