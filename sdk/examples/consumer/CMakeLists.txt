cmake_minimum_required(VERSION 3.21)
project(AstroZipCConsumer LANGUAGES C)
find_package(AstroZipCodec 1 CONFIG REQUIRED)
add_executable(consumer ../file.c)
target_link_libraries(consumer PRIVATE AstroZip::Codec)
if(WIN32)
    add_custom_command(TARGET consumer POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:AstroZip::Codec> $<TARGET_FILE_DIR:consumer> VERBATIM)
endif()
