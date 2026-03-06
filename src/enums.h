#ifndef ERRORS_H_
#define ERRORS_H_

enum tsp_error {
    TSP_OK = 0,
    TSP_MEMORY_CORRUPTION = 1,
    TSP_NOT_A_TOUR = 2,
    TSP_TOUR_COST_MISMATCH = 3,
    TSP_FILE_ERROR = 4,
    TSP_INVALID_FORMAT = 5,
    TSP_TYPE_NOT_SUPPORTED = 6
};

enum tsp_loglevel_t {//MAYBE more loglevels in the future
    TSP_LOG_SILENT = -1, // no logs at all
    TSP_LOG_CRITICAL = 0,
    TSP_LOG_ERROR = 1,
    TSP_LOG_WARNING = 2,
    TSP_LOG_INFO = 3
};

enum tsp_debuglevel_t {
    __TSP_NO_DEBUG = -1, // no debug checks at all, not even essential ones, use with caution
    TSP_DEBUG_ESSENTIAL = 0,
    TSP_DEBUG_BASIC = 1,
    TSP_DEBUG_CAREFULL = 2,
    TSP_DEBUG_PEDANTIC = 3
};

// Convert error code to human-readable string
char * tsp_strerr(int err_code);







#endif  /* ERRORS_H_ */