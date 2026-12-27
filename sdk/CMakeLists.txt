include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
option(ASTROZIP_SDK_SHARED "Build the C ABI as a shared library" ON)
option(ASTROZIP_SDK_EXAMPLES "Build the C-only SDK example" ${PROJECT_IS_TOP_LEVEL})
if(ASTROZIP_SDK_SHARED)
    add_library(astrozip_codec SHARED src/astrozip.cpp)
else()
    add_library(astrozip_codec STATIC src/astrozip.cpp)
    target_compile_definitions(astrozip_codec PUBLIC ASTROZIP_SDK_STATIC)
endif()
add_library(AstroZip::Codec ALIAS astrozip_codec)
set_target_properties(astrozip_codec PROPERTIES EXPORT_NAME Codec VERSION 1.0.0 SOVERSION 1
    CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON POSITION_INDEPENDENT_CODE ON
    WINDOWS_EXPORT_ALL_SYMBOLS OFF)
target_compile_definitions(astrozip_codec PRIVATE ASTROZIP_SDK_BUILD)
target_include_directories(astrozip_codec PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE ../src)
target_link_libraries(astrozip_codec PRIVATE BLAKE3::blake3 zstd::libzstd CFITSIO::cfitsio
    ZLIB::ZLIB EXPAT::EXPAT Threads::Threads)
if(WIN32)
    target_compile_definitions(astrozip_codec PRIVATE _WIN32_WINNT=0x0A00)
    target_link_libraries(astrozip_codec PRIVATE ws2_32)
    if(VCPKG_TARGET_TRIPLET MATCHES "windows-static$")
        target_compile_definitions(astrozip_codec PRIVATE XML_STATIC)
    endif()
endif()
if(MSVC)
    target_compile_options(astrozip_codec PRIVATE /utf-8 /W4 /permissive-)
else()
    target_compile_options(astrozip_codec PRIVATE -Wall -Wextra)
endif()
if(ASTROZIP_SDK_SHARED)
    if(APPLE)
        target_link_options(astrozip_codec PRIVATE "LINKER:-exported_symbols_list,${CMAKE_CURRENT_SOURCE_DIR}/cmake/exports.macos")
        set_property(TARGET astrozip_codec APPEND PROPERTY LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/cmake/exports.macos)
    elseif(UNIX)
        target_link_options(astrozip_codec PRIVATE "LINKER:--version-script=${CMAKE_CURRENT_SOURCE_DIR}/cmake/exports.map")
        set_property(TARGET astrozip_codec APPEND PROPERTY LINK_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/cmake/exports.map)
    endif()
endif()
if(ASTROZIP_SDK_EXAMPLES)
    add_executable(astrozip_sdk_example examples/file.c)
    target_link_libraries(astrozip_sdk_example PRIVATE AstroZip::Codec)
    if(MSVC)
        target_compile_options(astrozip_sdk_example PRIVATE /utf-8 /W4)
    endif()
    if(WIN32 AND ASTROZIP_SDK_SHARED)
        add_custom_command(TARGET astrozip_sdk_example POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:astrozip_codec>
                $<TARGET_FILE_DIR:astrozip_sdk_example> VERBATIM)
    endif()
endif()
configure_package_config_file(cmake/AstroZipCodecConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/AstroZipCodecConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/AstroZipCodec)
write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/AstroZipCodecConfigVersion.cmake
    VERSION 1.0.0 COMPATIBILITY SameMajorVersion)
# Component-only SDK installation leaves existing application downloads unchanged.
install(TARGETS astrozip_codec EXPORT AstroZipCodecTargets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT AstroZipSDK EXCLUDE_FROM_ALL
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT AstroZipSDK EXCLUDE_FROM_ALL
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT AstroZipSDK EXCLUDE_FROM_ALL)
install(FILES include/astrozip.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    COMPONENT AstroZipSDK EXCLUDE_FROM_ALL)
install(EXPORT AstroZipCodecTargets NAMESPACE AstroZip:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/AstroZipCodec
    COMPONENT AstroZipSDK EXCLUDE_FROM_ALL)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/AstroZipCodecConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/AstroZipCodecConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/AstroZipCodec COMPONENT AstroZipSDK EXCLUDE_FROM_ALL)
install(FILES ${PROJECT_SOURCE_DIR}/LICENSE ${PROJECT_SOURCE_DIR}/THIRD_PARTY_NOTICES.md
    DESTINATION share/astrozip-sdk COMPONENT AstroZipSDK EXCLUDE_FROM_ALL)
install(DIRECTORY ${PROJECT_SOURCE_DIR}/licenses/ DESTINATION share/astrozip-sdk/licenses
    COMPONENT AstroZipSDK EXCLUDE_FROM_ALL)
install(FILES examples/file.c DESTINATION share/astrozip-sdk/examples COMPONENT AstroZipSDK EXCLUDE_FROM_ALL)
install(FILES examples/python.py DESTINATION share/astrozip-sdk/examples COMPONENT AstroZipSDK EXCLUDE_FROM_ALL)
install(DIRECTORY examples/consumer DESTINATION share/astrozip-sdk/examples COMPONENT AstroZipSDK EXCLUDE_FROM_ALL)

install(FILES README.md DESTINATION share/astrozip-sdk COMPONENT AstroZipSDK EXCLUDE_FROM_ALL)
