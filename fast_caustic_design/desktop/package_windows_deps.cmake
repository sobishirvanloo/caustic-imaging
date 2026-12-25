# Copy the solver's non-system DLL dependencies into its application directory.
# Invoke on Windows via package_windows.ps1 after the GUI and solver are built.
if(NOT DEFINED SOLVER_EXE OR NOT EXISTS "${SOLVER_EXE}")
  message(FATAL_ERROR "Solver executable not found: ${SOLVER_EXE}")
endif()
if(NOT DEFINED STAGE_BIN OR NOT IS_DIRECTORY "${STAGE_BIN}")
  message(FATAL_ERROR "Staging bin directory not found: ${STAGE_BIN}")
endif()

file(GET_RUNTIME_DEPENDENCIES
  EXECUTABLES "${SOLVER_EXE}"
  RESOLVED_DEPENDENCIES_VAR resolved
  UNRESOLVED_DEPENDENCIES_VAR unresolved
  DIRECTORIES "${STAGE_BIN}" ${DEP_DIRS})

foreach(name IN LISTS unresolved)
  string(TOLOWER "${name}" lower)
  if(NOT lower MATCHES "^(api-ms-win-|ext-ms-win-)")
    message(FATAL_ERROR "Missing solver runtime DLL: ${name}. Add its folder to -DependencyDirs.")
  endif()
endforeach()

foreach(dep IN LISTS resolved)
  string(REPLACE "\\" "/" normalized "${dep}")
  string(TOLOWER "${normalized}" lower)
  if(lower MATCHES "^[a-z]:/windows/")
    continue()
  endif()
  get_filename_component(name "${dep}" NAME)
  if(NOT EXISTS "${STAGE_BIN}/${name}")
    file(COPY "${dep}" DESTINATION "${STAGE_BIN}")
    message(STATUS "Bundled solver dependency: ${name}")
  endif()
endforeach()
