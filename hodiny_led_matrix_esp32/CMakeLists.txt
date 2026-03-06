
# The following lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
# komentare bez diakritiky
cmake_minimum_required(VERSION 3.5)

# ====== RUCNE MENIS POUZE TADY ======
set(FW_VERSION "1.59")     # zvysis pri releasu
set(BUILD_FLAVOR "test")   # test nebo prod
# ===================================

# verze do ESP-IDF metadat (S3 branch ma prefix S napevno)
set(PROJECT_VER "E${FW_VERSION}")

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
# IDF_TARGET nemusi byt v tomto bode jeste inicializovany, tak ber i sdkconfig.
set(BRANCH_TARGET "")
if(DEFINED CONFIG_IDF_TARGET AND NOT CONFIG_IDF_TARGET STREQUAL "")
  set(BRANCH_TARGET "${CONFIG_IDF_TARGET}")
elseif(DEFINED IDF_TARGET AND NOT IDF_TARGET STREQUAL "")
  set(BRANCH_TARGET "${IDF_TARGET}")
elseif(DEFINED ENV{IDF_TARGET} AND NOT "$ENV{IDF_TARGET}" STREQUAL "")
  set(BRANCH_TARGET "$ENV{IDF_TARGET}")
else()
  if(DEFINED SDKCONFIG AND EXISTS "${SDKCONFIG}")
    set(_sdkconfig_path "${SDKCONFIG}")
  else()
    set(_sdkconfig_path "${CMAKE_SOURCE_DIR}/sdkconfig")
  endif()
  if(EXISTS "${_sdkconfig_path}")
    file(STRINGS "${_sdkconfig_path}" _idf_target_line REGEX "^CONFIG_IDF_TARGET=\"[^\"]+\"")
    if(_idf_target_line)
      string(REGEX REPLACE "^CONFIG_IDF_TARGET=\"([^\"]+)\"$" "\\1" BRANCH_TARGET "${_idf_target_line}")
    endif()
  endif()
endif()

if(BRANCH_TARGET STREQUAL "")
  if(GIT_BRANCH STREQUAL "hodiny_v1")
    set(BRANCH_TARGET "esp32")
    set(IDF_TARGET "esp32" CACHE STRING "ESP-IDF target forced by branch guard" FORCE)
    message(STATUS "IDF_TARGET nebyl nastaven, pro hodiny_v1 pouzivam esp32")
  elseif(GIT_BRANCH STREQUAL "hodiny_v2")
    set(BRANCH_TARGET "esp32s3")
    set(IDF_TARGET "esp32s3" CACHE STRING "ESP-IDF target forced by branch guard" FORCE)
    message(STATUS "IDF_TARGET nebyl nastaven, pro hodiny_v2 pouzivam esp32s3")
  endif()
endif()

if(GIT_BRANCH STREQUAL "hodiny_v1")
  if(NOT BRANCH_TARGET STREQUAL "esp32")
    message(FATAL_ERROR "Branch hodiny_v1 musi buildit pro esp32, ale target='${BRANCH_TARGET}'")
  endif()
elseif(GIT_BRANCH STREQUAL "hodiny_v2")
  if(NOT BRANCH_TARGET STREQUAL "esp32s3")
    message(FATAL_ERROR "Branch hodiny_v2 musi buildit pro esp32s3, ale target='${BRANCH_TARGET}'")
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

project("hodiny_esp32_${BUILD_FLAVOR}")

# SPIFFS web
spiffs_create_partition_image(spiffs ${CMAKE_SOURCE_DIR}/spiffs FLASH_IN_PROJECT)
