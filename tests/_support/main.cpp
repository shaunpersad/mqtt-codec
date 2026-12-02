// Catch 2.11 breaks into the debugger with the x86 instruction `int $3` on every Mac, which does not assemble on
// arm64. The tests never need to break into a debugger, so this turns the break off.
#define CATCH_BREAK_INTO_DEBUGGER()
// Catch 2.11 sizes its signal stack with SIGSTKSZ, which glibc 2.34 and later no longer define as a constant. The
// sanitizers report crashes, so the tests do not need Catch's signal handlers.
#define CATCH_CONFIG_NO_POSIX_SIGNALS
#define CATCH_CONFIG_MAIN
#include "../_catch/catch.hpp"
