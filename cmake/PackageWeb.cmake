# Packages a finished web build as a static site that any host can serve.
#
#   cmake --build --preset web-release --target dist
#
# Layout of dist/:
#   index.html          names the build folder, so hosts must not cache it for long
#   build/<hash>/...    everything else; the hash covers all of the files, so a new build gets new
#                       URLs and a cached file from an old build is never mixed with a new one
#   _headers            cache rules for Netlify and Cloudflare Pages
#   vercel.json         the same rules for Vercel
#
# Needs -DPP_BUILD_DIR=, -DPP_SOURCE_DIR= and -DPP_DIST_DIR=.

foreach(variable PP_BUILD_DIR PP_SOURCE_DIR PP_DIST_DIR)
    if(NOT ${variable})
        message(FATAL_ERROR "${variable} is not set")
    endif()
endforeach()

set(files paperpanda.js paperpanda.wasm paperpanda.data shell.css shell.js)

set(combined "")
foreach(name IN LISTS files)
    if(NOT EXISTS "${PP_BUILD_DIR}/${name}")
        message(FATAL_ERROR "${PP_BUILD_DIR}/${name} is missing. Build the web version first.")
    endif()
    file(SHA256 "${PP_BUILD_DIR}/${name}" hash)
    string(APPEND combined "${name}:${hash};")
endforeach()
string(SHA256 combined "${combined}")
string(SUBSTRING "${combined}" 0 12 version)
set(assets "build/${version}")

# Only what this script writes is removed.
file(REMOVE_RECURSE "${PP_DIST_DIR}/build")
file(REMOVE "${PP_DIST_DIR}/index.html")

foreach(name IN LISTS files)
    file(COPY "${PP_BUILD_DIR}/${name}" DESTINATION "${PP_DIST_DIR}/${assets}")
endforeach()
file(COPY "${PP_SOURCE_DIR}/web/host/_headers" "${PP_SOURCE_DIR}/web/host/vercel.json"
     DESTINATION "${PP_DIST_DIR}")

# Point the page at the build folder. shell.js then finds the .wasm and .data next to itself.
file(READ "${PP_BUILD_DIR}/paperpanda.html" page)
foreach(reference "href=\"shell.css\"" "src=\"shell.js\"" "src=\"paperpanda.js\"")
    string(REGEX REPLACE "=\"(.*)\"" "=\"${assets}/\\1\"" replacement "${reference}")
    # Emscripten's minifier may drop the quotes around an attribute.
    string(REPLACE "\"" "" unquoted "${reference}")
    string(FIND "${page}" "${reference}" quoted_at)
    string(FIND "${page}" "${unquoted}" unquoted_at)
    if(NOT quoted_at EQUAL -1)
        string(REPLACE "${reference}" "${replacement}" page "${page}")
    elseif(NOT unquoted_at EQUAL -1)
        string(REPLACE "${unquoted}" "${replacement}" page "${page}")
    else()
        message(FATAL_ERROR "paperpanda.html no longer contains ${reference}")
    endif()
endforeach()
file(WRITE "${PP_DIST_DIR}/index.html" "${page}")

message(STATUS "Packaged ${PP_DIST_DIR} (${assets})")
