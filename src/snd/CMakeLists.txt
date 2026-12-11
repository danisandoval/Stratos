# The game's sound driver, reimplemented natively (docs/decisions/0003-sound-driver.md). No dependencies: it works
# on a sound RAM image the caller owns.
add_library(stratos_snd STATIC driver.cpp music.cpp sequencer.cpp engine.cpp scsp.cpp effects.cpp dsp.cpp)
stratos_target(stratos_snd)
