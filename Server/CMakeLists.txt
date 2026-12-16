# Copyright (c) 2026, Fuze.page
# Fuze Human-oriented License v1
cmake_minimum_required(VERSION 3.28 FATAL_ERROR)

add_executable(MediaboardServer)
set_target_properties(MediaboardServer PROPERTIES ENABLE_EXPORTS ON)
target_compile_options(MediaboardServer PRIVATE -fno-omit-frame-pointer)
if(WITH_MAGICK)
  find_package(ImageMagick COMPONENTS Magick++ REQUIRED)
  add_compile_definitions( -DMAGICKCORE_QUANTUM_DEPTH=16 )
  add_compile_definitions( -DMAGICKCORE_HDRI_ENABLE=0 )
  include_directories(${ImageMagick_INCLUDE_DIRS})
  target_compile_definitions(MediaboardServer PRIVATE WITH_MAGICK)
  target_link_libraries(MediaboardServer PRIVATE ${ImageMagick_LIBRARIES})
else()
  message("Compiling without ImageMagick support. Certain features such as thumbnail creation will not work.")
endif()

if(WITH_WEBRTC)
  target_compile_definitions(MediaboardServer PRIVATE WITH_WEBRTC)
  target_link_libraries(MediaboardServer PRIVATE datachannel-static tiny-HMAC-c)
  target_sources(MediaboardServer PUBLIC FILE_SET CXX_MODULES FILES Room.cppm)
endif()

target_link_libraries(MediaboardServer
  PRIVATE
    Boost::json
    Boost::program_options
    FuzeHttp
)
target_sources(MediaboardServer
  PRIVATE
    main.cpp
    migrations.cpp
  PUBLIC
    FILE_SET CXX_MODULES FILES
      Board.cppm
      Config.cppm
      File.cppm
      MediaboardWebsocketSession.cppm
      Message.cppm
      Permission.cppm
      process_message.cppm
      resolvers.cppm
      State.cppm
      Thread.cppm
      urls.cppm
      urls_media.cppm
      urls_registration.cppm
      views.cppm
      views_media.cppm
      views_registration.cppm
)
set(frontend_list "") ## its a list which will be used as DEPENDS on add_custom_target
set(FRONTEND_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/frontend)
# file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/share/FuzeMediaboard/frontend)
file(GLOB_RECURSE frontend_files CONFIGURE_DEPENDS RELATIVE ${FRONTEND_SOURCE_DIR} ${FRONTEND_SOURCE_DIR}/*)
# \.template\.[^\\\/]+$
foreach(file ${frontend_files})
  message("Checking file ${file}")
  if(file MATCHES "^include/") # macro sources aint included in final doctree
    message("----skipping (is in include directory)")
    continue()
  elseif (file MATCHES "\.template\.[^\\\/]+$")
    message("----is template")
    set(frontend_definitions "")
    if (WITH_WEBRTC)
      set(frontend_definitions "-DWITH_WEBRTC=1")
    endif()
    # [AI glasnost] this section assisted by Claude Sonnet 5
    set(qualified_source ${FRONTEND_SOURCE_DIR}/${file})
    set(qualified_destination ${CMAKE_BINARY_DIR}/share/MediaboardServer/frontend/${file})
    set(depfile ${CMAKE_BINARY_DIR}/frontend_deps/${file}.d)

    get_filename_component(destination_dir ${qualified_destination} DIRECTORY)
    get_filename_component(depfile_dir ${depfile} DIRECTORY)
    file(MAKE_DIRECTORY ${destination_dir})
    file(MAKE_DIRECTORY ${depfile_dir})

    # Extract template name without .template.* suffix
    string(REGEX REPLACE "\.template\.[^\\\/]+$" "" template_basename "${file}")
    # Convert to uppercase token: index.html → INDEX
    string(TOUPPER "${template_basename}" template_token)
    string(REGEX REPLACE "[^A-Z0-9_]" "_" template_token "${template_token}")

    add_custom_command(
      OUTPUT ${qualified_destination}
      COMMAND ${CMAKE_C_COMPILER} # runs C preprocessor
              -E -P -CC -undef -nostdinc -x c -Wno-trigraphs -Wno-c23-extensions
              -D${template_token} ${frontend_definitions}
              -I ${FRONTEND_SOURCE_DIR} -I ${FRONTEND_SOURCE_DIR}/include
              -MMD -MF ${depfile} -MT ${qualified_destination}
              ${qualified_source} -o ${qualified_destination}
      DEPENDS ${qualified_source}
      DEPFILE ${depfile}
      COMMENT "Preprocessing ${file} :: ${template_token}"
      VERBATIM
    )
    list(APPEND frontend_list ${qualified_destination})
    # [AI glasnost] end AI-assisted section
  else()
    message("----is regular file")
    set(qualified_destination ${CMAKE_BINARY_DIR}/share/MediaboardServer/frontend/${file})
    add_custom_command(
      OUTPUT ${qualified_destination}
      COMMAND ${CMAKE_COMMAND} -E copy_if_different ${FRONTEND_SOURCE_DIR}/${file} ${qualified_destination}
      DEPENDS ${FRONTEND_SOURCE_DIR}/${file}
      COMMENT "Copying ${FRONTEND_SOURCE_DIR}/${file}"
    )
    list(APPEND frontend_list ${qualified_destination})
  endif()
endforeach()

add_custom_target(frontend ALL
  DEPENDS
    ${frontend_list}
)
set(current_data_destination ${data_destination}/MediaboardServer)
install(
  TARGETS MediaboardServer
  RUNTIME_DEPENDENCY_SET mediaboard_deps
  RUNTIME DESTINATION bin
)
message("Will exclude the following libraries from distribution (by regex):")
get_property(appimage_exclude_regexes_local GLOBAL PROPERTY appimage_exclude_regexes)
message("${appimage_exclude_regexes_local}")
install(RUNTIME_DEPENDENCY_SET mediaboard_deps
    DESTINATION lib      # relative to CMAKE_INSTALL_PREFIX
    PRE_EXCLUDE_REGEXES ${appimage_exclude_regexes_local}
)
install(
  DIRECTORY ${CMAKE_BINARY_DIR}/share/MediaboardServer/frontend
  DESTINATION ${current_data_destination}
)
configure_file(config.ini ${CMAKE_BINARY_DIR}/share/MediaboardServer/config.ini COPYONLY)
configure_file(database_template.sql ${CMAKE_BINARY_DIR}/share/MediaboardServer/database_template.sql COPYONLY)
add_custom_command(TARGET MediaboardServer POST_BUILD
  COMMAND ${CMAKE_BINARY_DIR}/bin/MediaboardServer --generate_manifest
  COMMENT "Generating manifest.json"
)

set(frontend_manifest_file ${CMAKE_BINARY_DIR}/share/MediaboardServer/manifest.json)
add_custom_command(
  OUTPUT ${frontend_manifest_file}
  COMMAND $<TARGET_FILE:MediaboardServer> --generate_manifest
  DEPENDS MediaboardServer ${frontend_list}
  COMMENT "Generating manifest.json"
  VERBATIM
)
add_custom_target(manifest ALL DEPENDS ${frontend_manifest_file})

install(
  FILES
    ${CMAKE_BINARY_DIR}/share/MediaboardServer/manifest.json
  DESTINATION ${current_data_destination}
  OPTIONAL
)
install(
  FILES
    config.ini
    database_template.sql
  DESTINATION ${current_data_destination}
)
add_dependencies(MediaboardServer
  frontend
)
