
cmake_minimum_required(VERSION 3.20)

project(Modern3DHouse LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenGL REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)

add_executable(Modern3DHouse
    src/main.cpp
)

target_link_libraries(Modern3DHouse PRIVATE
    glfw
    glad::glad
    glm::glm
    OpenGL::GL
)
