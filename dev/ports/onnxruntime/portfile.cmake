# Official CPU + DirectML binary distribution: no Python build or runtime dependency.
vcpkg_download_distfile(ARCHIVE
  URLS "https://api.nuget.org/v3-flatcontainer/microsoft.ml.onnxruntime.directml/1.24.4/microsoft.ml.onnxruntime.directml.1.24.4.nupkg"
  FILENAME "microsoft.ml.onnxruntime.directml.1.24.4.zip"
  SHA512 6633b2bf8f79be17d55e84c9a76bad4729fc8abd53148bc28f407d24ff106460574b4a05c7e958ed9099a927675528505fa12dc588b64f754eb585dc9814d5e0)
vcpkg_extract_source_archive(SOURCE_PATH ARCHIVE "${ARCHIVE}" NO_REMOVE_ONE_LEVEL)
file(INSTALL "${SOURCE_PATH}/build/native/include/" DESTINATION "${CURRENT_PACKAGES_DIR}/include")
vcpkg_download_distfile(DML_ARCHIVE
  URLS "https://api.nuget.org/v3-flatcontainer/microsoft.ai.directml/1.15.4/microsoft.ai.directml.1.15.4.nupkg"
  FILENAME "microsoft.ai.directml.1.15.4.zip"
  SHA512 fde767f56904abc90fd53f65d8729c918ab7f6e3c5e1ecdd479908fc02b4535cf2b0860f7ab2acb9b731d6cb809b72c3d5d4d02853fb8f5ea022a47bc44ef285)
vcpkg_extract_source_archive(DML_SOURCE ARCHIVE "${DML_ARCHIVE}" NO_REMOVE_ONE_LEVEL)
file(INSTALL "${DML_SOURCE}/LICENSE.txt" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}" RENAME DirectML-LICENSE.txt)
foreach(CONFIG IN ITEMS release debug)
  if(CONFIG STREQUAL "debug")
    set(PREFIX "debug/")
  else()
    set(PREFIX "")
  endif()
  file(INSTALL "${SOURCE_PATH}/runtimes/win-x64/native/onnxruntime.dll" DESTINATION "${CURRENT_PACKAGES_DIR}/${PREFIX}bin")
  file(INSTALL "${DML_SOURCE}/bin/x64-win/DirectML.dll" DESTINATION "${CURRENT_PACKAGES_DIR}/${PREFIX}bin")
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
