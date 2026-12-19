cmake_minimum_required(VERSION 3.28)

project(sillybullet VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(SILLYBULLET_SERVER_URL "https://silly-bullet-api.idontknowhatimdoing.com" CACHE STRING "Server the app uses without --server")

# Prebuilt Qt in deps/ (scripts/qt.sh); the presets point CMAKE_PREFIX_PATH there.
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Concurrent Test)

qt_standard_project_setup()
enable_testing()

if(MSVC)
    add_compile_options(/W4 /WX /permissive- /utf-8 /MP)
    # Debug builds and tests run under AddressSanitizer when Visual Studio has it (component "C++ AddressSanitizer").
    cmake_path(GET CMAKE_CXX_COMPILER PARENT_PATH SILLYBULLET_COMPILER_DIR)
    set(SILLYBULLET_ASAN_DLL "${SILLYBULLET_COMPILER_DIR}/clang_rt.asan_dynamic-x86_64.dll")
    if(EXISTS "${SILLYBULLET_ASAN_DLL}")
        string(REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}") # the two exclude each other
        add_compile_options($<$<CONFIG:Debug>:/fsanitize=address>)
        add_link_options($<$<CONFIG:Debug>:/INCREMENTAL:NO>)
    else()
        message(STATUS "AddressSanitizer is not installed; Debug builds run without it")
    endif()
else()
    add_compile_options(-Wall -Wextra -Wpedantic -Werror $<$<CONFIG:Debug>:-fsanitize=address,undefined>)
    add_link_options($<$<CONFIG:Debug>:-fsanitize=address,undefined>)
endif()

# Everything but the widgets, so most tests run without a display.
add_library(sillybullet_core STATIC
    src/core/AccountClient.cpp
    src/core/ApiClient.cpp
    src/core/ChatJson.cpp
    src/core/ChatSession.cpp
    src/core/EventStream.cpp
    src/core/FileCache.cpp
    src/core/FileDownload.cpp
    src/core/FileUpload.cpp
    src/core/LinkText.cpp
    src/core/MessageFinder.cpp
    src/core/SseParser.cpp
)
target_include_directories(sillybullet_core PUBLIC src)
target_link_libraries(sillybullet_core PUBLIC Qt6::Core Qt6::Network Qt6::Concurrent)

add_library(sillybullet_platform STATIC src/platform/TokenStore.h)
target_include_directories(sillybullet_platform PUBLIC src)
target_link_libraries(sillybullet_platform PUBLIC Qt6::Core)
if(WIN32)
    target_sources(sillybullet_platform PRIVATE src/platform/TokenStore_win.cpp)
    target_link_libraries(sillybullet_platform PRIVATE advapi32)
elseif(APPLE)
    target_sources(sillybullet_platform PRIVATE src/platform/TokenStore_mac.cpp)
    target_link_libraries(sillybullet_platform PRIVATE "-framework Security" "-framework CoreFoundation")
endif()

add_library(sillybullet_ui STATIC
    src/ui/AttachmentView.cpp
    src/ui/ChatPage.cpp
    src/ui/Composer.cpp
    src/ui/ConversationView.cpp
    src/ui/ImageFile.cpp
    src/ui/LoginPage.cpp
    src/ui/MainWindow.cpp
    src/ui/MediaGallery.cpp
    src/ui/MessageRow.cpp
    src/ui/MessageText.cpp
    src/ui/PhotoViewer.cpp
    src/ui/Theme.cpp
)
target_link_libraries(sillybullet_ui PUBLIC sillybullet_core sillybullet_platform Qt6::Widgets)

set(SILLYBULLET_APP_SOURCES src/app/main.cpp)
if(WIN32)
    list(APPEND SILLYBULLET_APP_SOURCES src/app/sillybullet.rc)
endif()
qt_add_executable(sillybullet WIN32 MACOSX_BUNDLE ${SILLYBULLET_APP_SOURCES})
target_link_libraries(sillybullet PRIVATE sillybullet_ui)
target_compile_definitions(sillybullet PRIVATE
    SILLYBULLET_VERSION="${PROJECT_VERSION}" SILLYBULLET_SERVER_URL="${SILLYBULLET_SERVER_URL}")

qt_add_executable(sillybullet-icon-export src/app/IconExport.main.cpp)
target_link_libraries(sillybullet-icon-export PRIVATE sillybullet_ui)
set_target_properties(sillybullet-icon-export PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tools")

set(SILLYBULLET_QT_BIN_DIR "${QT6_INSTALL_PREFIX}/${QT6_INSTALL_BINS}")
if(WIN32)
    # Makes the build folder runnable.
    add_custom_command(TARGET sillybullet POST_BUILD
        COMMAND "${SILLYBULLET_QT_BIN_DIR}/windeployqt.exe" --no-translations --no-compiler-runtime
            --no-system-d3d-compiler --no-opengl-sw --verbose 0 "$<TARGET_FILE:sillybullet>"
        VERBATIM)
    if(EXISTS "${SILLYBULLET_ASAN_DLL}")
        add_custom_command(TARGET sillybullet POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${SILLYBULLET_ASAN_DLL}" "$<TARGET_FILE_DIR:sillybullet>"
            VERBATIM)
    endif()
endif()

# A test lives next to the code it tests: Thing.cpp -> Thing.test.cpp. Tests run on Qt's offscreen platform and
# never show anything on the desktop.
add_library(sillybullet_testing STATIC src/testing/FakeHttpServer.cpp)
target_link_libraries(sillybullet_testing PUBLIC sillybullet_core Qt6::Test)

function(sillybullet_add_test name source)
    qt_add_executable(${name} ${source} src/testing/NoErrorDialogs.cpp)
    target_link_libraries(${name} PRIVATE sillybullet_ui sillybullet_testing)
    # Away from sillybullet.exe, whose deployed plugins lack the offscreen one.
    set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tests")
    # To a file: CTest shows nothing of what Qt Test prints on Windows.
    add_test(NAME ${name} COMMAND ${name} -o "${CMAKE_BINARY_DIR}/tests/${name}.txt,txt" -o -,txt)
    set_tests_properties(${name} PROPERTIES TIMEOUT 60 SKIP_REGULAR_EXPRESSION "SKIP   :")
    set_property(TEST ${name} PROPERTY ENVIRONMENT_MODIFICATION
        "PATH=path_list_prepend:${SILLYBULLET_QT_BIN_DIR}"
        "PATH=path_list_prepend:${SILLYBULLET_COMPILER_DIR}"
        "QT_QPA_PLATFORM=set:offscreen"
        "QT_QPA_FONTDIR=set:$ENV{WINDIR}/Fonts"
        "QT_PLUGIN_PATH=set:${QT6_INSTALL_PREFIX}/${QT6_INSTALL_PLUGINS}")
endfunction()

sillybullet_add_test(TextTest src/core/Text.test.cpp)
sillybullet_add_test(TransferTest src/core/Transfer.test.cpp)
sillybullet_add_test(MessageFinderTest src/core/MessageFinder.test.cpp)
sillybullet_add_test(ChatSessionTest src/core/ChatSession.test.cpp)
sillybullet_add_test(AccountClientTest src/core/AccountClient.test.cpp)
# Skipped without SILLYBULLET_E2E_SERVER: needs the whole local stack (scripts/selftest.sh).
sillybullet_add_test(EndToEndTest src/ui/EndToEnd.integration.test.cpp)
