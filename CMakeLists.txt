set(NAME raygene3d)

set(UTIL_DIR ${CMAKE_CURRENT_SOURCE_DIR}/util)
set(UTIL_SOURCE
  ${UTIL_DIR}/array.h
  ${UTIL_DIR}/array.cpp
  ${UTIL_DIR}/buffer.h
  ${UTIL_DIR}/buffer.cpp
  ${UTIL_DIR}/property.h
  ${UTIL_DIR}/property.cpp
  ${UTIL_DIR}/storage.h
  ${UTIL_DIR}/storage.cpp
  ${UTIL_DIR}/types.h
  ${UTIL_DIR}/types.cpp
)
set(UTIL_STORAGE_DIR ${UTIL_DIR}/storage)
set(UTIL_STORAGE_SOURCE
  ${UTIL_STORAGE_DIR}/local_storage.h
  ${UTIL_STORAGE_DIR}/local_storage.cpp
  ${UTIL_STORAGE_DIR}/remote_storage.h
  ${UTIL_STORAGE_DIR}/remote_storage.cpp
)

set(SOURCE util.h util.cpp
  ${UTIL_SOURCE}
  ${UTIL_STORAGE_SOURCE}
)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${SOURCE})

add_library(${NAME}-util STATIC ${SOURCE})

target_include_directories(${NAME}-util PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/../3rdparty
)

if(UNIX)
  find_package(Threads REQUIRED)
  target_link_libraries(${NAME}-util PUBLIC
    Threads::Threads
    ${CMAKE_DL_LIBS}
  )
endif()
