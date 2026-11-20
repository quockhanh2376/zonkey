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
# Số phiên bản: một chỗ duy nhất, src/platform/windows/full/resource.h
# ---------------------------------------------------------------------------
file(STRINGS src/platform/windows/full/resource.h ZONKEY_VERSION_LINE REGEX "define ZONKEY_VERSION_STR")
string(REGEX MATCH "\"([0-9.]+)\"" _ "${ZONKEY_VERSION_LINE}")
set(ZONKEY_VERSION "${CMAKE_MATCH_1}")
if(NOT ZONKEY_VERSION)
    message(FATAL_ERROR "Không đọc được ZONKEY_VERSION_STR trong resource.h")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS src/platform/windows/full/resource.h)

# ---------------------------------------------------------------------------
# Core Sources (engine Telex, kế thừa từ Cay)
# ---------------------------------------------------------------------------
set(CORE_SOURCES
    src/core/CayData.cpp
    src/core/CayEngine.cpp
)

# Phần dùng chung Windows + macOS: từ điển gõ kỹ thuật và tự sửa lỗi gõ tiếng Anh.
set(SHARED_SOURCES
    src/shared/TechDictionaryCore.cpp
    src/shared/SpellFixCore.cpp
)
set(SHARED_DATA
    src/shared/data/zonkey-dict.txt
    src/shared/data/english-words.txt
)

# ID bản build: mã commit (kèm "-dev" nếu mã nguồn còn sửa dở), cập nhật ở mỗi lần build.
add_custom_target(zonkey-buildinfo
    COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_CURRENT_SOURCE_DIR}
        -DOUT=${CMAKE_CURRENT_BINARY_DIR}/generated/build_info.h
        -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/build_info.cmake
    BYPRODUCTS ${CMAKE_CURRENT_BINARY_DIR}/generated/build_info.h
    VERBATIM)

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
        src/platform/windows/full/TechDictionaryWin.cpp
        src/platform/windows/full/Shortcut.cpp
        src/platform/windows/full/SpellFixWin.cpp
        src/platform/windows/full/zonkey.rc
    )

    add_executable(zonkey WIN32 ${CORE_SOURCES} ${SHARED_SOURCES} ${PLATFORM_FULL_SOURCES} ${PLATFORM_SHARED_SOURCES})
    target_include_directories(zonkey PRIVATE src/core src/shared src/platform/windows/shared src/platform/windows/full
        ${CMAKE_CURRENT_BINARY_DIR}/generated)

    add_dependencies(zonkey zonkey-buildinfo)
    set_property(SOURCE src/platform/windows/full/zonkey.rc APPEND PROPERTY OBJECT_DEPENDS
        ${CMAKE_CURRENT_BINARY_DIR}/generated/build_info.h)

    # Từ điển có sẵn được nhúng qua zonkey.rc; build lại khi danh sách hoặc manifest đổi.
    set_property(SOURCE src/platform/windows/full/zonkey.rc APPEND PROPERTY OBJECT_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/src/shared/data/zonkey-dict.txt
        ${CMAKE_CURRENT_SOURCE_DIR}/src/shared/data/english-words.txt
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
    file(TO_NATIVE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/src/shared/data/zonkey-dict.txt" ZONKEY_DICT_NATIVE)
    string(REPLACE "\\" "\\\\" ZONKEY_DICT_RC_PATH "${ZONKEY_DICT_NATIVE}")
    file(TO_NATIVE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/src/shared/data/english-words.txt" ZONKEY_WORDS_NATIVE)
    string(REPLACE "\\" "\\\\" ZONKEY_WORDS_RC_PATH "${ZONKEY_WORDS_NATIVE}")
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/zonkey_tests.rc
        "#include \"resource.h\"\nIDR_TECH_DICT RCDATA \"${ZONKEY_DICT_RC_PATH}\"\nIDR_ENGLISH_WORDS RCDATA \"${ZONKEY_WORDS_RC_PATH}\"\n")
    add_executable(zonkey-tests ${CORE_SOURCES} ${SHARED_SOURCES}
        src/platform/windows/full/TechDictionaryWin.cpp
        src/platform/windows/full/Shortcut.cpp
        src/platform/windows/full/ConfigManager.cpp
        src/platform/windows/full/SpellFixWin.cpp
        tests/zonkey_tests.cpp
        ${CMAKE_CURRENT_BINARY_DIR}/zonkey_tests.rc)
    set_property(SOURCE ${CMAKE_CURRENT_BINARY_DIR}/zonkey_tests.rc APPEND PROPERTY OBJECT_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/src/shared/data/zonkey-dict.txt
        ${CMAKE_CURRENT_SOURCE_DIR}/src/shared/data/english-words.txt)
    target_include_directories(zonkey-tests PRIVATE src/core src/shared src/platform/windows/full)
    target_compile_options(zonkey-tests PRIVATE /W3 /EHsc /utf-8 /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS)
    enable_testing()
    add_test(NAME zonkey-tests COMMAND zonkey-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/src/shared/data/zonkey-dict.txt)

elseif(APPLE)
    # -----------------------------------------------------------------------
    # Zonkey cho macOS (Zonkey.app): app thanh menu, bắt phím bằng CGEventTap.
    # -----------------------------------------------------------------------
    set(PLATFORM_SOURCES
        src/platform/macos/AppDelegate.mm
        src/platform/macos/MacInputInjector.mm
        src/platform/macos/MacHookManager.mm
        src/platform/macos/MacResources.mm
    )

    set_source_files_properties(
        ${PLATFORM_SOURCES}
        PROPERTIES COMPILE_FLAGS "-fobjc-arc"
    )

    # Hai danh sách từ nằm trong Zonkey.app/Contents/Resources
    set_source_files_properties(${SHARED_DATA} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)

    # MACOSX_BUNDLE makes it an .app bundle
    add_executable(zonkey MACOSX_BUNDLE ${CORE_SOURCES} ${SHARED_SOURCES} ${PLATFORM_SOURCES} ${SHARED_DATA})
    target_include_directories(zonkey PRIVATE src/core src/shared src/platform/macos ${CMAKE_CURRENT_BINARY_DIR}/generated)
    add_dependencies(zonkey zonkey-buildinfo)
    set_target_properties(zonkey PROPERTIES OUTPUT_NAME "Zonkey")

    # Bundle configuration
    set_target_properties(zonkey PROPERTIES
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.zonkey.zonkey"
        MACOSX_BUNDLE_BUNDLE_NAME "Zonkey"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${ZONKEY_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${ZONKEY_VERSION}"
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/src/platform/macos/Info.plist.in
    )

    # Link frameworks
    find_library(COCOA_FRAMEWORK Cocoa)
    find_library(COREGRAPHICS_FRAMEWORK CoreGraphics)
    find_library(CARBON_FRAMEWORK Carbon)
    find_library(SERVICEMANAGEMENT_FRAMEWORK ServiceManagement)

    target_link_libraries(zonkey PRIVATE
        ${COCOA_FRAMEWORK}
        ${COREGRAPHICS_FRAMEWORK}
        ${CARBON_FRAMEWORK}
        ${SERVICEMANAGEMENT_FRAMEWORK}
    )

    # Mã Objective-C++ cần exceptions để dùng std::function/unordered_map an toàn; chỉ bỏ RTTI.
    target_compile_options(zonkey PRIVATE -Os -fno-rtti)
endif()

# ---------------------------------------------------------------------------
# Test dùng chung (chạy được cả trên Windows và macOS): engine + từ điển + sửa lỗi gõ.
# ---------------------------------------------------------------------------
add_executable(zonkey-core-tests ${CORE_SOURCES} ${SHARED_SOURCES} tests/core_tests.cpp)
target_include_directories(zonkey-core-tests PRIVATE src/core src/shared)
if(MSVC)
    target_compile_options(zonkey-core-tests PRIVATE /W3 /EHsc /utf-8 /D_CRT_SECURE_NO_WARNINGS)
endif()
enable_testing()
add_test(NAME zonkey-core-tests COMMAND zonkey-core-tests
    ${CMAKE_CURRENT_SOURCE_DIR}/src/shared/data/zonkey-dict.txt
    ${CMAKE_CURRENT_SOURCE_DIR}/src/shared/data/english-words.txt)

# ---------------------------------------------------------------------------
# Fcitx5 Plugin (Linux) - bản của Cay, giữ lại làm nền cho Zonkey trên Ubuntu sau này
# ---------------------------------------------------------------------------
option(BUILD_FCITX5 "Build Fcitx5 Plugin" OFF)
if(BUILD_FCITX5)
    add_subdirectory(src/platform/fcitx5)
endif()
