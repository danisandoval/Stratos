add_library(stratos_sat STATIC
  memory.cpp
  machine.cpp
  devices.cpp
  scu.cpp
  bios.cpp
  snapshot.cpp
  fatal.cpp)
stratos_target(stratos_sat)
target_link_libraries(stratos_sat PUBLIC stratos_cd stratos_core stratos_snd)
