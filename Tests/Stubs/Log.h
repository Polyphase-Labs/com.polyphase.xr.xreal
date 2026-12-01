#pragma once

// Stands in for the engine's Log.h so the connection code can be built without the engine.

#include <cstdarg>
#include <cstdio>

inline void LogDebug(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    printf("\n");
    fflush(stdout);
}
