#ifndef TERMINAL_H_
#define TERMINAL_H_

//define some udefull colors for terminal output

//thanks casucci
#ifdef _WIN32
#include <windows.h>

static inline void setup_windows_console() {
    // Get the standard output handle
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut == INVALID_HANDLE_VALUE) return;

    // Get the current console mode
    DWORD dwMode = 0;
    if (!GetConsoleMode(hOut, &dwMode)) return;

    // Enable Virtual Terminal Processing (ANSI escape codes)
    dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    SetConsoleMode(hOut, dwMode);
}
#endif

#define COLOR_RESET "\033[0m"
#define COLOR_RED "\033[31m"
#define COLOR_YELLOW "\033[33m"
#define COLOR_GREEN "\033[32m"
#define COLOR_WHITE "\033[37m"


#define COLOR_BOLD "\033[1m"
#define COLOR_UNDERLINE "\033[4m"

#define _PAINT(color, text) color text COLOR_RESET

#endif /* TERMINAL_H_ */