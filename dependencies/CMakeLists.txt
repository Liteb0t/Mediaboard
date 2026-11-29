cmake_minimum_required(VERSION 3.23)

option(FUZEHTTP_EXAMPLE "" OFF)
add_subdirectory(FuzeHttp)
if(WITH_WEBRTC)
  option(NO_EXAMPLES "" ON) # Removes dependence on nlohmann::json
  option(NO_TESTS "" ON)
  add_subdirectory(libdatachannel)
  add_subdirectory(tiny-HMAC-c)
endif()

# exclude stuff like GlibC from AppImage library bundling
# excludelist.txt originates from:
# https://github.com/AppImageCommunity/pkg2appimage/blob/master/excludelist
file(STRINGS "excludelist.txt" raw_exclude_list)
message("Raw exclude list:")
message("${raw_exclude_list}")
set(excludelist_regexes "")
foreach(line IN LISTS raw_exclude_list)
  string(STRIP "${line}" line)
  if(NOT line STREQUAL "")
  	message("[dependencies/CMakeLists.txt] Excluding pre-emptively ${line}")
  	list(APPEND excludelist_regexes "${line}")
  endif()
endforeach()

set_property(GLOBAL PROPERTY appimage_exclude_regexes "${excludelist_regexes}")
