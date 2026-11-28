# CPU-only official binary distribution: no Python build or runtime dependency.
vcpkg_download_distfile(ARCHIVE
  URLS "https://api.nuget.org/v3-flatcontainer/microsoft.ml.onnxruntime/1.23.2/microsoft.ml.onnxruntime.1.23.2.nupkg"
  FILENAME "microsoft.ml.onnxruntime.1.23.2.zip"
  SHA512 b15027986e717e2e095bb614ef48d8eb3e24496682b77f6d9f24479eacbb4252c81c0e1167e981067cca50a0238496324f23c33f2f765ae8bb318fe4160b3698)
vcpkg_extract_source_archive(SOURCE_PATH ARCHIVE "${ARCHIVE}" NO_REMOVE_ONE_LEVEL)
file(INSTALL "${SOURCE_PATH}/build/native/include/" DESTINATION "${CURRENT_PACKAGES_DIR}/include")
foreach(CONFIG IN ITEMS release debug)
  if(CONFIG STREQUAL "debug")
    set(PREFIX "debug/")
  else()
    set(PREFIX "")
  endif()
  file(INSTALL "${SOURCE_PATH}/runtimes/win-x64/native/onnxruntime.dll" DESTINATION "${CURRENT_PACKAGES_DIR}/${PREFIX}bin")
  if(VCPKG_TARGET_IS_MINGW)
    find_program(DLLTOOL NAMES x86_64-w64-mingw32-dlltool dlltool REQUIRED)
    file(WRITE "${CURRENT_BUILDTREES_DIR}/onnxruntime.def" "LIBRARY onnxruntime.dll\nEXPORTS\nOrtGetApiBase\n")
    file(MAKE_DIRECTORY "${CURRENT_PACKAGES_DIR}/${PREFIX}lib")
    vcpkg_execute_required_process(COMMAND "${DLLTOOL}" -d "${CURRENT_BUILDTREES_DIR}/onnxruntime.def"
      -l "${CURRENT_PACKAGES_DIR}/${PREFIX}lib/libonnxruntime.dll.a" -D onnxruntime.dll
      WORKING_DIRECTORY "${CURRENT_BUILDTREES_DIR}" LOGNAME "dlltool-${CONFIG}")
  else()
    file(INSTALL "${SOURCE_PATH}/runtimes/win-x64/native/onnxruntime.lib" DESTINATION "${CURRENT_PACKAGES_DIR}/${PREFIX}lib")
  endif()
endforeach()
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/onnxruntimeConfig.cmake" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
file(INSTALL "${SOURCE_PATH}/LICENSE" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}" RENAME copyright)
file(INSTALL "${SOURCE_PATH}/ThirdPartyNotices.txt" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}" OPTIONAL)
