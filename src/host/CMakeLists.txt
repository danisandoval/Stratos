# The PC platform's host code that needs no window or device (D0004): settings ini, atomic files, the field pacer,
# the frame log. No SDL, so the tests link it.
add_library(stratos_host STATIC ini.cpp settings.cpp settings_rows.cpp atomic_file.cpp frame_log.cpp disc_locate.cpp)
stratos_target(stratos_host)
