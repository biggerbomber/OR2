#include "enums.h"

void tsp_print_header(enum  tsp_loglevel_t log_level ) {
    switch (log_level)
    {
    case TSP_LOG_WARNING:
        printf(_PAINT(COLOR_BOLD COLOR_YELLOW, "[WARNING]: "));
        break;
    case TSP_LOG_RESULTS:
        printf(_PAINT(COLOR_BOLD COLOR_GREEN, "[RESULT]: "));
        break;
    case TSP_LOG_INFO:
        printf(_PAINT(COLOR_BOLD COLOR_WHITE, "[INFO]: "));
        break;
    default:
        break;
    }
}
