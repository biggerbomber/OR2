#ifndef ERRORS_H_
#define ERRORS_H_

enum tsp_error {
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

#define tsp_die(debug_level,boolean, error_str, ...) do { \
    if(DEBUG >= debug_level && boolean) { \
        printf(error_str, ##__VA_ARGS__); \
        assert(0 && error_str); \
    } \
} while(0)

#define tsp_log(log_level, error_str, ...) do { \
    if(VERBOSE >= log_level) { \
        printf(error_str, ##__VA_ARGS__); \
    } \
} while(0)




#endif  /* ERRORS_H_ */