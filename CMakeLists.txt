cmake_minimum_required(VERSION 3.22)
project(LANTransfer VERSION 0.6.19 DESCRIPTION "LAN Transfer" LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(VENDOR ${CMAKE_CURRENT_SOURCE_DIR}/vendor)
set(SQL ${VENDOR}/sqlite-amalgamation-3500400)
if(NOT EXISTS "${SQL}/sqlite3.c" OR NOT EXISTS "${VENDOR}/json.hpp")
    message(FATAL_ERROR "Prepare dependencies with python3 tools/deps.py")
endif()
add_subdirectory(${VENDOR}/boringssl-0.20250415.0 bor EXCLUDE_FROM_ALL)
add_library(db STATIC ${SQL}/sqlite3.c)
target_include_directories(db PUBLIC ${SQL})
target_compile_definitions(db PRIVATE SQLITE_OMIT_LOAD_EXTENSION)

add_library(nearcore STATIC
    core/adapters/auth.cpp
    core/adapters/discovery.cpp
    core/adapters/link.cpp
    core/adapters/store.cpp
    core/application/engine.cpp
    core/application/sessions.cpp
    core/application/transfer.cpp)
target_include_directories(nearcore PUBLIC core ${VENDOR})
target_link_libraries(nearcore PUBLIC db ssl crypto)
if(WIN32)
    target_link_libraries(nearcore PUBLIC ws2_32 iphlpapi crypt32 bcrypt advapi32)
    target_compile_definitions(nearcore PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
if(MINGW)
    target_link_libraries(nearcore PUBLIC winpthread)
endif()
if(MSVC)
    target_compile_options(nearcore PUBLIC /utf-8)
endif()

if(ANDROID)
    add_library(near SHARED bindings/jni/bridge.cpp)
    target_link_libraries(near PRIVATE nearcore)
    target_link_options(near PRIVATE -Wl,--exclude-libs,ALL -Wl,-z,max-page-size=16384)
    return()
endif()

option(NEAR_DESKTOP "Build Qt desktop client" ON)
if(NEAR_DESKTOP)
    find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets Network)
    add_executable(Near WIN32
        apps/desktop/main.cpp
        apps/desktop/avatar.cpp
        apps/desktop/tray.cpp
        apps/desktop/titlebar.cpp
        apps/desktop/preferences.cpp
        apps/desktop/devicename.cpp
        apps/desktop/autostart.cpp
        apps/desktop/theme.cpp
        apps/desktop/selection.cpp
        apps/desktop/range.cpp
        apps/desktop/pairing.cpp
        apps/desktop/runtime.cpp
        apps/desktop/actions.cpp
        apps/desktop/localfiles.cpp
        apps/desktop/drafts.cpp
        apps/desktop/composer.cpp
        apps/desktop/filepicker.cpp
        apps/desktop/timeline.cpp)
    file(GLOB controls CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/apps/android/app/src/main/res/drawable/ic_*.xml")
    qt_add_resources(Near controls PREFIX "/controls" BASE "apps/android/app/src/main/res/drawable" FILES ${controls})
    qt_add_resources(Near icons PREFIX "/" FILES packaging/linux/near-chat.svg)
    target_link_libraries(Near PRIVATE nearcore Qt6::Widgets Qt6::Network)
    if(UNIX AND NOT APPLE)
        target_link_options(Near PRIVATE -Wl,--exclude-libs,ALL)
    endif()
    install(TARGETS Near RUNTIME DESTINATION bin)
endif()

enable_testing()
foreach(test IN ITEMS pair chat recovery discovery group)
    add_executable(${test}_test tests/${test}.cpp)
    target_link_libraries(${test}_test PRIVATE nearcore)
    add_test(NAME ${test} COMMAND ${test}_test)
endforeach()
add_executable(bulk_test EXCLUDE_FROM_ALL tests/bulk.cpp)
target_link_libraries(bulk_test PRIVATE nearcore)
