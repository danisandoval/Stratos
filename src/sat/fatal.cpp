#include "core/crash.h"
#include "sat/memory.h"

namespace stratos::sat {

void fatal(const std::string& message) {
    if (fatal_throws) throw FatalError{message};
    core::crash(message);
}

}  // namespace stratos::sat
