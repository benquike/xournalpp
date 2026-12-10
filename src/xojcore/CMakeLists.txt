cmake_minimum_required(VERSION 3.18)
project(xojcore LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(xojcore STATIC
    src/KnowledgeEngine.cpp
)

target_include_directories(xojcore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(EMSCRIPTEN)
    add_executable(xojcore_wasm
        src/wasm_bindings.cpp
    )
    target_link_libraries(xojcore_wasm PRIVATE xojcore)
    target_link_options(xojcore_wasm PRIVATE
        "--bind"
        "-sMODULARIZE=1"
        "-sEXPORT_NAME=createXojCore"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sENVIRONMENT=web,webview,worker"
    )
endif()
