# Included only by the Waveshare S3 2.16 custom wake-word build.
list(APPEND SOURCES "${CMAKE_CURRENT_LIST_DIR}/alarm/book.cc"
                    "${CMAKE_CURRENT_LIST_DIR}/assistant/face.cc"
                    "${CMAKE_CURRENT_LIST_DIR}/hanzi/panel.cc"
                    "${CMAKE_CURRENT_LIST_DIR}/alarm/device.cc"
                    "${CMAKE_CURRENT_LIST_DIR}/audio/wake_settings.cc"
                    "${CMAKE_CURRENT_LIST_DIR}/focus/device.cc"
                    "${CMAKE_CURRENT_LIST_DIR}/focus/panel.cc"
                    "${CMAKE_CURRENT_LIST_DIR}/home/weather.cc"
                    "${CMAKE_CURRENT_LIST_DIR}/home/view.cc"
                    "${CMAKE_CURRENT_LIST_DIR}/home/device.cc")
list(APPEND INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}")
add_compile_definitions(CAIBAO_WAKE_SETTINGS=1 CAIBAO_FOCUS=1 CAIBAO_DESKTOP=1)
