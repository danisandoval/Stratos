add_library(stratos_core STATIC crash.cpp profile.cpp)
stratos_target(stratos_core)
target_link_libraries(stratos_core PUBLIC dbghelp)
