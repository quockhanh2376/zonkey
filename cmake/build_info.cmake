# Chạy ở MỖI lần build (không chỉ lúc configure): ghi mã commit đang build vào build_info.h.
# Mã nguồn còn thay đổi chưa commit thì thêm "-dev", để phân biệt với bản release sạch.
# Gọi: cmake -DSRC=<thư mục repo> -DOUT=<đường dẫn build_info.h> -P build_info.cmake
set(commit "unknown")
find_program(GIT_EXE git)
if(GIT_EXE)
    execute_process(COMMAND ${GIT_EXE} -C ${SRC} rev-parse --short=7 HEAD
        OUTPUT_VARIABLE hash OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE rc)
    if(rc EQUAL 0 AND hash)
        set(commit "${hash}")
        execute_process(COMMAND ${GIT_EXE} -C ${SRC} status --porcelain
            OUTPUT_VARIABLE dirty OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        if(dirty)
            set(commit "${hash}-dev")
        endif()
    endif()
endif()

set(content "#pragma once\n#define ZONKEY_COMMIT \"${commit}\"\n")
set(old "")
if(EXISTS ${OUT})
    file(READ ${OUT} old)
endif()
# Chỉ ghi khi đổi, để không build lại vô ích.
if(NOT old STREQUAL content)
    file(WRITE ${OUT} "${content}")
endif()
