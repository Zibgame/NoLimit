if(NOT TARGET onnxruntime::onnxruntime)
  get_filename_component(_ort_prefix "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
  add_library(onnxruntime::onnxruntime SHARED IMPORTED)
  if(MINGW)
    set(_ort_implib "${_ort_prefix}/lib/libonnxruntime.dll.a")
  else()
    set(_ort_implib "${_ort_prefix}/lib/onnxruntime.lib")
  endif()
  set_target_properties(onnxruntime::onnxruntime PROPERTIES
    IMPORTED_IMPLIB "${_ort_implib}"
    IMPORTED_LOCATION "${_ort_prefix}/bin/onnxruntime.dll"
    INTERFACE_INCLUDE_DIRECTORIES "${_ort_prefix}/include")
  unset(_ort_prefix)
  unset(_ort_implib)
endif()
