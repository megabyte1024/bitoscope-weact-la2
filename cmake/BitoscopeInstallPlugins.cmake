# SPDX-License-Identifier: MIT

function(bitoscope_install_plugins output_dir destination)
  # WHY: Never install output folder: it keeps programs of plugins removed or renamed since it was made.
  if(ARGN)
    install(TARGETS ${ARGN} RUNTIME DESTINATION ${destination})
    if(WIN32)
      install(DIRECTORY "${output_dir}/" DESTINATION ${destination} FILES_MATCHING PATTERN "*.dll")
    endif()
  endif()
endfunction()
