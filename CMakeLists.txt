# The following five lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

add_compile_options(-Wno-stringop-truncation)
add_compile_options(-Wno-stringop-overflow)

set(EXTRA_COMPONENT_DIRS
    ./components/components/bsp_extra
    ./components/components/ui
    )

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(project-name123)
