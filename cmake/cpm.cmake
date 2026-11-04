set(CPM_DOWNLOAD_VERSION 0.40.2)

set(CPM_DOWNLOAD_LOCATION "${LIB_DIR}/cpm/CPM_${CPM_DOWNLOAD_VERSION}.cmake")

# Expand relative path. This is important if the provided path contains a tilde (~)
get_filename_component(CPM_DOWNLOAD_LOCATION ${CPM_DOWNLOAD_LOCATION} ABSOLUTE)

function(download_cpm)
  message(STATUS "Downloading CPM.cmake to ${CPM_DOWNLOAD_LOCATION}")
  file(DOWNLOAD
       https://github.com/cpm-cmake/CPM.cmake/releases/download/v${CPM_DOWNLOAD_VERSION}/CPM.cmake
       ${CPM_DOWNLOAD_LOCATION}
  )
endfunction()

if(NOT (EXISTS ${CPM_DOWNLOAD_LOCATION}))
  download_cpm()
else()
  # resume download if it previously failed
  file(READ ${CPM_DOWNLOAD_LOCATION} check)
  if("${check}" STREQUAL "")
    download_cpm()
  endif()
  unset(check)
endif()

include(${CPM_DOWNLOAD_LOCATION})

# Call before CPMAddPackage(NAME <name> VERSION <version> ... SOURCE_DIR <dir>). A configure must never delete or
# overwrite a dependency checkout: from a fresh build directory, FetchContent removes SOURCE_DIR before it clones into
# it.
# - CPM_<name>_SOURCE set: CPM uses that directory as is, unchecked.
# - <dir> has a CMakeLists.txt: the first capture group of <version_regex> in <dir>/<version_file> must equal
#   <version>. Then <dir> becomes CPM_<name>_SOURCE, so it is used as is and nothing is fetched; otherwise the
#   configure stops.
# - <dir> is missing or empty: it is fetched, but only when its real path lies inside this source tree, so a libs/
#   symlink to another checkout is never cleared.
# - anything else (a non-empty <dir> without a CMakeLists.txt) stops the configure.
function(didicompensator_guard_dependency_dir name dir version version_file version_regex)
  if(NOT "${CPM_${name}_SOURCE}" STREQUAL "")
    return()
  endif()

  set(use_existing_hint "pass -DCPM_${name}_SOURCE=<path to a ${name} checkout>")
  if(EXISTS "${dir}/CMakeLists.txt")
    set(found_version "")
    if(EXISTS "${dir}/${version_file}")
      file(READ "${dir}/${version_file}" version_text)
      if(version_text MATCHES "${version_regex}")
        set(found_version "${CMAKE_MATCH_1}")
      endif()
    endif()
    if(found_version STREQUAL "")
      message(FATAL_ERROR "${name}: cannot read the version of the existing ${dir} from ${dir}/${version_file}, so "
                          "it cannot be checked against the pinned ${version}. CMake will not delete or fetch over "
                          "it. Update or replace ${dir} with ${name} ${version} yourself, or ${use_existing_hint}."
      )
    endif()
    if(NOT found_version VERSION_EQUAL version)
      message(FATAL_ERROR "${name}: the existing ${dir} is version ${found_version}, but this project pins "
                          "${version}. CMake will not delete or fetch over it. Update or replace ${dir} with ${name} "
                          "${version} yourself, or ${use_existing_hint}."
      )
    endif()
    message(STATUS "${name}: using the existing ${dir} (${found_version}) without fetching (${use_existing_hint} "
                   "to use another one)"
    )
    set(CPM_${name}_SOURCE
        "${dir}"
        PARENT_SCOPE
    )
    return()
  endif()

  file(GLOB existing_entries LIST_DIRECTORIES true "${dir}/*" "${dir}/.*")
  if(existing_entries)
    message(FATAL_ERROR "${name}: ${dir} is not empty but has no CMakeLists.txt. CMake will not delete it to fetch "
                        "${name}. Repair or remove it yourself, or ${use_existing_hint}."
    )
  endif()

  get_filename_component(parent_dir "${dir}" DIRECTORY)
  get_filename_component(dir_name "${dir}" NAME)
  file(MAKE_DIRECTORY "${parent_dir}")
  file(REAL_PATH "${parent_dir}" real_parent_dir)
  set(real_dir "${real_parent_dir}/${dir_name}")
  if(EXISTS "${dir}")
    file(REAL_PATH "${dir}" real_dir)
  endif()
  file(REAL_PATH "${CMAKE_CURRENT_SOURCE_DIR}" real_source_dir)
  cmake_path(IS_PREFIX real_source_dir "${real_dir}" NORMALIZE inside_source_tree)
  if(NOT inside_source_tree)
    message(FATAL_ERROR "${name}: refusing to fetch into ${dir}. Its real path ${real_dir} is outside this source "
                        "tree (${real_source_dir}), for example because libs/ is a symlink to another checkout, and "
                        "fetching clears the directory first. Either ${use_existing_hint}, or make ${parent_dir} a "
                        "real directory inside this checkout."
    )
  endif()
endfunction()

