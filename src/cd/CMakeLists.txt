add_library(stratos_cd STATIC
  sha1.cpp
  chd_disc.cpp
  iso9660.cpp)
stratos_target(stratos_cd)
target_link_libraries(stratos_cd PRIVATE chdr-static)
