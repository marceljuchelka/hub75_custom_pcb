
# The following lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
# komentare bez diakritiky
cmake_minimum_required(VERSION 3.5)

# ====== RUCNE MENIS POUZE TADY ======
set(FW_VERSION "1.57")     # zvysis pri releasu
set(BUILD_FLAVOR "test")   # test nebo prod
# ===================================

# verze do ESP-IDF metadat (S3 branch ma prefix S napevno)
set(PROJECT_VER "S${FW_VERSION}")

# --- git branch export (volitelne, ale uzitecne do logu) ---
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
add_compile_definitions(BUILD_FLAVOR="${BUILD_FLAVOR}")

# branch/target guard, aby se nikdy neprohodil chip
if(GIT_BRANCH STREQUAL "hodiny_v1")
  if(NOT IDF_TARGET STREQUAL "esp32")
    message(FATAL_ERROR "Branch hodiny_v1 musi buildit pro esp32, ale IDF_TARGET='${IDF_TARGET}'")
  endif()
elseif(GIT_BRANCH STREQUAL "hodiny_v2")
  if(NOT IDF_TARGET STREQUAL "esp32s3")
    message(FATAL_ERROR "Branch hodiny_v2 musi buildit pro esp32s3, ale IDF_TARGET='${IDF_TARGET}'")
  endif()
endif()

# prepinac test/prod
if("${BUILD_FLAVOR}" STREQUAL "test")
  add_compile_definitions(OTA_ENV=OTA_ENV_TEST)
  add_compile_definitions(WIFI_PROFILE_TEST)
elseif("${BUILD_FLAVOR}" STREQUAL "prod")
  add_compile_definitions(OTA_ENV=OTA_ENV_PROD)
  add_compile_definitions(WIFI_PROFILE_PROD)
else()
  message(FATAL_ERROR "BUILD_FLAVOR musi byt 'test' nebo 'prod'")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)

project("hodiny_esp32_s3_${BUILD_FLAVOR}")

# SPIFFS web
spiffs_create_partition_image(spiffs ${CMAKE_SOURCE_DIR}/spiffs FLASH_IN_PROJECT)
