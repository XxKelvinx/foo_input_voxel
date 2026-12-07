# The parts of the foobar2000 SDK an input component needs: pfc, foobar2000_SDK, foobar2000_component_client and
# the import library of shared.dll. The source lists come from the SDK's own project files, so a newer SDK works
# without changes here.
function(fb2k_sources_from_vcxproj out dir vcxproj)
  file(READ "${dir}/${vcxproj}" _proj)
  string(REGEX MATCHALL "<ClCompile Include=\"[^\"]+\"" _items "${_proj}")
  set(_files "")
  foreach(_i IN LISTS _items)
    string(REGEX REPLACE "<ClCompile Include=\"([^\"]+)\"" "\\1" _f "${_i}")
    string(REPLACE "\\" "/" _f "${_f}")
    list(APPEND _files "${dir}/${_f}")
  endforeach()
  set(${out} ${_files} PARENT_SCOPE)
endfunction()

fb2k_sources_from_vcxproj(FB2K_PFC_SOURCES "${FB2K_SDK_DIR}/pfc" pfc.vcxproj)
fb2k_sources_from_vcxproj(FB2K_SDK_SOURCES "${FB2K_SDK_DIR}/foobar2000/SDK" foobar2000_SDK.vcxproj)
fb2k_sources_from_vcxproj(FB2K_CLIENT_SOURCES "${FB2K_SDK_DIR}/foobar2000/foobar2000_component_client"
  foobar2000_component_client.vcxproj)

add_library(fb2k_sdk STATIC ${FB2K_PFC_SOURCES} ${FB2K_SDK_SOURCES} ${FB2K_CLIENT_SOURCES})
target_include_directories(fb2k_sdk PUBLIC "${FB2K_SDK_DIR}" "${FB2K_SDK_DIR}/foobar2000")
target_compile_definitions(fb2k_sdk PUBLIC UNICODE _UNICODE)
# as the SDK's own Release configuration: no RTTI, fast floating point, small code
target_compile_options(fb2k_sdk PRIVATE /GR- /fp:fast /W3 $<$<NOT:$<CONFIG:Debug>>:/O1>)
target_link_libraries(fb2k_sdk PUBLIC "${FB2K_SDK_DIR}/foobar2000/shared/shared-x64.lib")
