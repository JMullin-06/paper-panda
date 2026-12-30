# Settings for the Emscripten (WebAssembly) build. Included by the top-level
# CMakeLists.txt only when EMSCRIPTEN is set; native builds never read this file.

# Emscripten disables C++ exception catching by default, and save recovery, audio
# fallback and level loading rely on try/catch. The flag is needed both when
# compiling and when linking.
add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-fwasm-exceptions>)
add_link_options(-fwasm-exceptions)

# On by default. It needs the account API (backend/) behind the same address, which a static host
# does not have: configure with -DPP_ACCOUNTS=OFF for one.
option(PP_ACCOUNTS "Browser build: open on a login screen" ON)

# Link settings for the game's page: paperpanda.html/.js/.wasm/.data
function(pp_configure_web_executable target)
  set_target_properties(${target} PROPERTIES SUFFIX ".html")

  # assets/ is packed into the .data file and mounted at /assets, so the game's
  # relative "assets/..." paths work unchanged from the working directory "/".
  set(asset_dir "${PROJECT_SOURCE_DIR}/assets")

  # The page around the canvas. It decides how big the game is; the game follows.
  set(shell "${PROJECT_SOURCE_DIR}/web/shell.html")

  # Its stylesheet and script, served beside it.
  set(page_files "${PROJECT_SOURCE_DIR}/web/shell.css" "${PROJECT_SOURCE_DIR}/web/shell.js")
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${page_files} "$<TARGET_FILE_DIR:${target}>"
    VERBATIM
  )

  # Loads the saved files from browser storage before the game starts, and writes them back.
  set(pre_js "${PROJECT_SOURCE_DIR}/web/pre.js")

  if(PP_ACCOUNTS)
    # The login form. Its styles are in shell.css.
    set(accounts_js "${PROJECT_SOURCE_DIR}/web/accounts.js")
    target_link_options(${target} PRIVATE "SHELL:--pre-js \"${accounts_js}\"")
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${accounts_js}")
  endif()

  target_link_options(${target} PRIVATE
    -lidbfs.js
    "SHELL:--pre-js \"${pre_js}\""
    "SHELL:--shell-file \"${shell}\""
    "SHELL:--preload-file \"${asset_dir}@/assets\""
    "SHELL:--exclude-file \"*.DS_Store\""
    -sALLOW_MEMORY_GROWTH=1
    # The default stack is 64 KB, far less than native threads get.
    -sSTACK_SIZE=1MB
  )

  # Relink (and so repackage) when an asset is added, removed or edited. Depending on the
  # files alone misses removals, so also depend on a list of their names, which is only
  # rewritten when it changes.
  file(GLOB_RECURSE asset_files CONFIGURE_DEPENDS "${asset_dir}/*")
  set(manifest "${CMAKE_CURRENT_BINARY_DIR}/asset_manifest.txt")
  file(CONFIGURE OUTPUT "${manifest}" CONTENT "${asset_files}\n" @ONLY)
  set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${manifest}" "${shell}" "${pre_js}"
    ${page_files} ${asset_files})

    # A static site in dist/, ready to upload (see docs/WEB.md). Not part of the default build.
    add_custom_target(dist
        COMMAND "${CMAKE_COMMAND}"
            "-DPP_BUILD_DIR=$<TARGET_FILE_DIR:${target}>"
            "-DPP_SOURCE_DIR=${PROJECT_SOURCE_DIR}"
            "-DPP_DIST_DIR=${PROJECT_SOURCE_DIR}/dist"
            -P "${PROJECT_SOURCE_DIR}/cmake/PackageWeb.cmake"
        COMMENT "Packaging dist/"
        VERBATIM)
    add_dependencies(dist ${target})
endfunction()
