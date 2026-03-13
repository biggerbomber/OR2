#ifndef ERRORS_H_
#define ERRORS_H_

#include "terminal.h"

enum tsp_error { //UNUSED FOR NOW, MAY WANT TO DELETE LATER
    TSP_OK = 0,                     
    TSP_MEMORY_CORRUPTION = 1,      
    TSP_NOT_A_TOUR = 2,
    TSP_TOUR_COST_MISMATCH = 3,
    TSP_FILE_ERROR = 4,
    TSP_INVALID_FORMAT = 5,
    TSP_TYPE_NOT_SUPPORTED = 6,
    TSP_INVALID_PARAMETERS = 7
};

enum tsp_loglevel_t {           // ERRORS ARE LOGGED INDEPENDENTLY OF LOGLEVEL BECAUSE THEY DEPEND ON DEBUG LEVEL
    TSP_LOG_SILENT = -1,        // NO EXTRA LOGS (ONLY OPENS GNU PLOT OR WRITES A FILE,...)
    TSP_LOG_WARNING = 0,        // ONLY LOGS WARNINGS
    TSP_LOG_RESULTS = 1,        // LOGS ALSO RESULTS (WHETHER CHECK TOUR ARE CONSITENT, LOGS SOLUTIONS,...)
    TSP_LOG_INFO = 2            // LOGGIN IS MY PASSION
};

enum tsp_debuglevel_t {
    __TSP_NO_DEBUG = -1,        // NO DEBUG
    TSP_DEBUG_BASIC = 0,        // ONLY CHECKS THAT IF THEY FAIL STOP THE PROGRAM
    TSP_DEBUG_CAREFULL = 1,     // CONTROLS NUMERICAL CORRECTNESS OF METHODS 
    TSP_DEBUG_PEDANTIC = 2      // I LOVE DEBUGGING
};

// Convert error code to human-readable string
char * tsp_strerr(int err_code);

static inline void tsp_print_header(enum  tsp_loglevel_t log_level ) {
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






#endif  /* ERRORS_H_ */