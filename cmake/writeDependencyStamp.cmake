if(NOT DEFINED PANS_DEPS_STAMP_FILE OR NOT DEFINED PANS_DEPS_STAMP_VALUE)
    message(FATAL_ERROR "Dependency stamp file and value are required")
endif()

# 第三方库安装完成之后，写入缓存标记
get_filename_component(stamp_directory "${PANS_DEPS_STAMP_FILE}" DIRECTORY)
file(MAKE_DIRECTORY "${stamp_directory}")
file(WRITE "${PANS_DEPS_STAMP_FILE}" "${PANS_DEPS_STAMP_VALUE}\n")