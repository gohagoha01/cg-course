cmake_minimum_required(VERSION 3.10)
project(week14_srs CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)

# glad (gl:core=3.3) және stb_image.h third_party/ ішіне setup.sh арқылы түседі
add_executable(app main.cpp third_party/glad/src/gl.c)
target_include_directories(app PRIVATE third_party/glad/include third_party/stb)
target_link_libraries(app PRIVATE glfw OpenGL::GL ${CMAKE_DL_LIBS})

# Сурет папкасы: жұмыс директориясына тәуелсіз болу үшін абсолют жол
target_compile_definitions(app PRIVATE ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/")
