#include "errors.h"

char * tsp_strerr(int err_code) {
    switch (err_code) {
        case TSP_OK:
            return "No error.";
        case TSP_MEMORY_CORRUPTION:
            return "Memory corruption detected.";
        case TSP_NOT_A_TOUR:
            return "The solution is not a valid tour.";
        case TSP_TOUR_COST_MISMATCH:
            return "The computed cost does not match the declared cost.";
        default:
            return "Unknown error code.";
    }
}
