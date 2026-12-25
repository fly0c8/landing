# Homepage of the ZeroC8 games: C++ compiled to WebAssembly, drawn with WebGPU.
#   emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=Release && cmake --build build-web
# The complete site is then in build-web/site.
cmake_minimum_required(VERSION 3.16)
project(Landing LANGUAGES CXX)
if(NOT EMSCRIPTEN)
  message(FATAL_ERROR "This is a web page. Configure it with: emcmake cmake -S . -B build-web")
endif()
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(SITE ${CMAKE_CURRENT_BINARY_DIR}/site)
add_executable(app src/main.cpp src/gpu.cpp src/logo.cpp src/news.cpp src/text.cpp src/page.cpp)
set_target_properties(app PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${SITE})
target_include_directories(app SYSTEM PRIVATE vendor)
target_compile_options(app PRIVATE -Wall -Wextra -fno-exceptions -fno-rtti)
target_link_options(app PRIVATE
  -sUSE_WEBGPU=1 -sENVIRONMENT=web -sFILESYSTEM=0 -sALLOW_MEMORY_GROWTH=1
  "-sEXPORTED_FUNCTIONS=['_main','_malloc','_free']")

# The static files: page, imprint, controller script for the games, pictures and fonts
file(GLOB_RECURSE WEB_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/web/*)
add_custom_target(web ALL COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/web ${SITE} DEPENDS ${WEB_FILES})
