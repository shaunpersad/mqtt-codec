// Catch 2.11 breaks into the debugger with the x86 instruction `int $3` on every Mac, which does not assemble on
// arm64. The tests never need to break into a debugger, so this turns the break off.
#define CATCH_BREAK_INTO_DEBUGGER()
#define CATCH_CONFIG_MAIN
#include "../_catch/catch.hpp"
