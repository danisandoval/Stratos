// A developer's sampling profiler (the performance survey, 2026-12-13): with STRATOS_PROFILE=<file> a thread samples the
// calling thread's stack about every millisecond (suspend, read the context, walk the stack, resume) and, when the
// program ends, writes each function's self and inclusive share of the samples to <file>. No effect without the
// variable. Windows only (dbghelp, as the crash handler).
#pragma once

namespace stratos::core {

// Starts sampling the calling thread when STRATOS_PROFILE is set; the report is written at exit.
void start_profile_from_env();

}  // namespace stratos::core
