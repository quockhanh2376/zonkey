cmake_minimum_required(VERSION 3.20)
project(zonkey LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build for both Apple Silicon and Intel" FORCE)
    enable_language(OBJCXX)
endif()

# ---------------------------------------------------------------------------
# Core Sources (engine Telex, kế thừa từ Cay)
# ---------------------------------------------------------------------------
set(CORE_SOURCES
    src/core/CayData.cpp
    src/core/CayEngine.cpp
)

# ---------------------------------------------------------------------------
# OS-Specific setup
# ---------------------------------------------------------------------------
if(WIN32)
    set(PLATFORM_SHARED_SOURCES
        src/platform/windows/shared/InputInjector.cpp
        src/platform/windows/shared/KeyboardHookManager.cpp
    )

    # Strip CMake-injected /EHsc and /GR so we can override them cleanly
    string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    string(REPLACE "/GR"   "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")

    # -----------------------------------------------------------------------
    # Zonkey Target (zonkey.exe) - Native Win32 with Resource Dialog (.rc)
    # -----------------------------------------------------------------------
    set(PLATFORM_FULL_SOURCES
        src/platform/windows/full/main_full.cpp
        src/platform/windows/full/ConfigManager.cpp
        src/platform/windows/full/TechDictionary.cpp
        src/platform/windows/full/Shortcut.cpp
        src/platform/windows/full/SpellFix.cpp
        src/platform/windows/full/zonkey.rc
    )

    add_executable(zonkey WIN32 ${CORE_SOURCES} ${PLATFORM_FULL_SOURCES} ${PLATFORM_SHARED_SOURCES})
    target_include_directories(zonkey PRIVATE src/core src/platform/windows/shared src/platform/windows/full
        ${CMAKE_CURRENT_BINARY_DIR}/generated)

    # ID bản build: mã commit (kèm "-dev" nếu mã nguồn còn sửa dở), cập nhật ở mỗi lần build.
    add_custom_target(zonkey-buildinfo
        COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_CURRENT_SOURCE_DIR}
            -DOUT=${CMAKE_CURRENT_BINARY_DIR}/generated/build_info.h
            -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/build_info.cmake
        BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/generated/build_info.h
        VERBATIM)
    add_dependencies(zonkey zonkey-buildinfo)
    set_property(SOURCE src/platform/windows/full/zonkey.rc APPEND PROPERTY OBJECT_DEPENDS
        ${CMAKE_CURRENT_BINARY_DIR}/generated/build_info.h)

    # Từ điển có sẵn được nhúng qua zonkey.rc; build lại khi danh sách hoặc manifest đổi.
    set_property(SOURCE src/platform/windows/full/zonkey.rc APPEND PROPERTY OBJECT_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/windows/full/zonkey-dict.txt
        ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/windows/full/english-words.txt
        ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/windows/full/zonkey.manifest)

    target_compile_options(zonkey PRIVATE
        /W3 /O1 /Os /GS- /EHs-c- /GR- /Gy /MT /utf-8
        /DUNICODE /D_UNICODE /DWIN32 /D_WINDOWS /DNDEBUG
    )

    target_link_options(zonkey PRIVATE
        /NODEFAULTLIB:msvcrt.lib /NODEFAULTLIB:msvcrtd.lib
        /NODEFAULTLIB:libcmtd.lib /NODEFAULTLIB:vcruntimed.lib /NODEFAULTLIB:ucrtd.lib
        /SUBSYSTEM:WINDOWS /OPT:REF /OPT:ICF /MANIFEST:NO
    )

    target_link_libraries(zonkey PRIVATE
        kernel32.lib user32.lib gdi32.lib shell32.lib advapi32.lib comctl32.lib
        libcmt.lib libvcruntime.lib libucrt.lib libcpmt.lib
    )

    # -----------------------------------------------------------------------
    # Tests (zonkey-tests.exe) - console program, exit code 0 = pass
    # -----------------------------------------------------------------------
    # Test cũng nhúng đúng danh sách có sẵn, để kiểm tra LoadBundled() như trong app.
    file(TO_NATIVE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/windows/full/zonkey-dict.txt" ZONKEY_DICT_NATIVE)
    string(REPLACE "\\" "\\\\" ZONKEY_DICT_RC_PATH "${ZONKEY_DICT_NATIVE}")
    file(TO_NATIVE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/src/platform/windows/full/english-words.txt" ZONKEY_WORDS_NATIVE)
    string(REPLACE "\\" "\\\\" ZONKEY_WORDS_RC_PATH "${ZONKEY_WORDS_NATIVE}")
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/zonkey_tests.rc
        "#include \"resource.h\"\nIDR_TECH_DICT RCDATA \"${ZONKEY_DICT_RC_PATH}\"\nIDR_ENGLISH_WORDS RCDATA \"${ZONKEY_WORDS_RC_PATH}\"\n")
    add_executable(zonkey-tests ${CORE_SOURCES}
        src/platform/windows/full/TechDictionary.cpp
        src/platform/windows/full/Shortcut.cpp
        src/platform/windows/full/ConfigManager.cpp
        src/platform/windows/full/SpellFix.cpp
        tests/zonkey_tests.cpp
        ${CMAKE_CURRENT_BINARY_DIR}/zonkey_tests.rc)
    set_property(SOURCE ${CMAKE_CURRENT_BINARY_DIR}/zonkey_tests.rc APPEND PROPERTY OBJECT_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/windows/full/zonkey-dict.txt
        ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/windows/full/english-words.txt)
    target_include_directories(zonkey-tests PRIVATE src/core src/platform/windows/full)
    target_compile_options(zonkey-tests PRIVATE /W3 /EHsc /utf-8 /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS)
    enable_testing()
    add_test(NAME zonkey-tests COMMAND zonkey-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/windows/full/zonkey-dict.txt)

elseif(APPLE)
    # Bản macOS của Cay, giữ lại làm nền cho Zonkey trên Mac sau này (chưa có từ điển).
    set(PLATFORM_SOURCES
        src/platform/macos/AppDelegate.mm
        src/platform/macos/MacInputInjector.mm
        src/platform/macos/MacHookManager.mm
    )

    set_source_files_properties(
        ${PLATFORM_SOURCES}
        PROPERTIES COMPILE_FLAGS "-fobjc-arc"
    )

    # MACOSX_BUNDLE makes it an .app bundle
    add_executable(cay MACOSX_BUNDLE ${CORE_SOURCES} ${PLATFORM_SOURCES})
    target_include_directories(cay PRIVATE src/core src/platform/macos)

    # Bundle configuration
    set_target_properties(cay PROPERTIES
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.tctvn.cay"
        MACOSX_BUNDLE_BUNDLE_NAME "Cay"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "1.0.7"
        MACOSX_BUNDLE_BUNDLE_VERSION "1"
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/macos/Info.plist.in
    )

    # Link frameworks
    find_library(COCOA_FRAMEWORK Cocoa)
    find_library(COREGRAPHICS_FRAMEWORK CoreGraphics)
    find_library(CARBON_FRAMEWORK Carbon)
    find_library(SERVICEMANAGEMENT_FRAMEWORK ServiceManagement)

    target_link_libraries(cay PRIVATE
        ${COCOA_FRAMEWORK}
        ${COREGRAPHICS_FRAMEWORK}
        ${CARBON_FRAMEWORK}
        ${SERVICEMANAGEMENT_FRAMEWORK}
    )

    # Compile options for minimal size on macOS
    target_compile_options(cay PRIVATE -Os -fno-exceptions -fno-rtti)
endif()

# ---------------------------------------------------------------------------
# Fcitx5 Plugin (Linux) - bản của Cay, giữ lại làm nền cho Zonkey trên Ubuntu sau này
# ---------------------------------------------------------------------------
option(BUILD_FCITX5 "Build Fcitx5 Plugin" OFF)
if(BUILD_FCITX5)
    add_subdirectory(src/platform/fcitx5)
endif()
