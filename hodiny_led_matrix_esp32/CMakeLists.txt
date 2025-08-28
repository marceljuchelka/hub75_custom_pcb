# The following lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
# komentare bez diakritiky
cmake_minimum_required(VERSION 3.5)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# --- git branch export ---
execute_process(
  COMMAND git rev-parse --abbrev-ref HEAD
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  OUTPUT_VARIABLE GIT_BRANCH
  OUTPUT_STRIP_TRAILING_WHITESPACE
)
if(GIT_BRANCH STREQUAL "HEAD" AND DEFINED ENV{GITHUB_REF_NAME})
  set(GIT_BRANCH $ENV{GITHUB_REF_NAME})
endif()
add_compile_definitions(GIT_BRANCH="${GIT_BRANCH}")

project("hodiny_led_matrix_esp32")
spiffs_create_partition_image(spiffs ${CMAKE_SOURCE_DIR}/spiffs FLASH_IN_PROJECT)


