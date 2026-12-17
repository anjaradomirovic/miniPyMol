cmake_minimum_required(VERSION 3.16)
project(miniPyMol LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# GLFW (prozor + input) - isto kao na vezbama
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(external/glfw)

# GLAD (ucitavanje OpenGL funkcija)
add_library(glad STATIC external/glad/src/gl.c)
target_include_directories(glad PUBLIC external/glad/include)

add_executable(miniPyMol
        src/main.cpp
        src/update.cpp
        src/pdb.cpp
        src/rendering.cpp)

target_include_directories(miniPyMol PRIVATE src external/glm)
target_link_libraries(miniPyMol PRIVATE glfw glad ${CMAKE_DL_LIBS})

# Putanje do shadera i podataka (kao RG_SHADER_DIR na vezbama)
target_compile_definitions(miniPyMol PRIVATE
        RG_SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
        RG_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")