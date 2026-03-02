#ifndef ERRORS_H_
#define ERRORS_H_

enum tsp_error {
    TSP_OK = 0,
    TSP_MEMORY_CORRUPTION = 1,
    TSP_NOT_A_TOUR = 2,
    TSP_TOUR_COST_MISMATCH = 3,
    TSP_FILE_ERROR = 4,
    TSP_INVALID_ISTANCE_FORMAT = 5,
    TSP_ISTANCE_TYPE_NOT_SUPPORTED = 6
};

// Convert error code to human-readable string
char * tsp_strerr(int err_code);


#endif  /* ERRORS_H_ */