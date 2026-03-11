#include "enums.h"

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
        case TSP_FILE_ERROR:
            return "Error related to file handling (e.g., file not found, read error).";
        case TSP_INVALID_FORMAT:
            return "The TSP instance/solution file format is invalid or not compliant with TSPLIB95.";
        case TSP_TYPE_NOT_SUPPORTED:
            return "The TSP instance/solution type is not supported.";
        case TSP_INVALID_PARAMETERS:
            return "Invalid parameters passed to the function.";
        default:
            return "Unknown error code.";
    }
}
