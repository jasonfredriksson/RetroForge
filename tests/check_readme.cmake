# Verify README screenshot references and a few captions that must stay
# aligned with the current app. Run from CTest as the `docs` test.

if(NOT DEFINED RETROFORGE_SOURCE_DIR)
    message(FATAL_ERROR "RETROFORGE_SOURCE_DIR is required")
endif()

set(readme_path "${RETROFORGE_SOURCE_DIR}/README.md")
if(NOT EXISTS "${readme_path}")
    message(FATAL_ERROR "README.md is missing")
endif()

file(READ "${readme_path}" readme)

string(REGEX MATCHALL "screenshots/[A-Za-z0-9_.-]+\\.png" readme_images "${readme}")
list(LENGTH readme_images image_count)
if(image_count LESS 1)
    message(FATAL_ERROR "README.md does not reference any screenshots/*.png images")
endif()

foreach(image IN LISTS readme_images)
    set(image_path "${RETROFORGE_SOURCE_DIR}/${image}")
    if(NOT EXISTS "${image_path}")
        message(FATAL_ERROR "README.md references missing image: ${image}")
    endif()
endforeach()

if(readme MATCHES "captured before the VGA font")
    message(FATAL_ERROR "README.md still says the screenshots predate the VGA font")
endif()

if(NOT readme MATCHES "estimated upload")
    message(FATAL_ERROR "README.md speed-test caption should mention estimated upload")
endif()

if(NOT EXISTS "${RETROFORGE_SOURCE_DIR}/resources/fonts/VGA.ttf")
    message(FATAL_ERROR "Bundled VGA font is missing: resources/fonts/VGA.ttf")
endif()

message(STATUS "README documentation check passed (${image_count} screenshot references)")
