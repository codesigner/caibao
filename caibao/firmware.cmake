# Included only by the Waveshare S3 2.16 custom wake-word build.
list(APPEND SOURCES "${CMAKE_CURRENT_LIST_DIR}/audio/wake_settings.cc")
list(APPEND INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}")
add_compile_definitions(CAIBAO_WAKE_SETTINGS=1)
