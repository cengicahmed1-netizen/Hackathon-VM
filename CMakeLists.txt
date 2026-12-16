cmake_minimum_required(VERSION 3.15)
project(HackathonVM LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)


find_package(Drogon CONFIG REQUIRED)


add_executable(sarajevo_server
    Backend/src/main.cpp
    Backend/src/api/Apicontroller.cc
)


target_include_directories(sarajevo_server PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Backend/include
)

target_link_libraries(sarajevo_server PRIVATE
    Drogon::Drogon
)
target_compile_definitions(sarajevo_server PRIVATE
    DROGON_STATIC=
    TRANTOR_STATIC=
)