#ifndef ERRORS_H_
#define ERRORS_H_

#include "terminal.h"
#include <stdio.h>

enum tsp_instance_greedy_sol_type_t{
    TSP_NEAREST_NEIGHBOR = 0,   //greedy solution obtained with nearest neighbor heuristic
    TSP_EXTRA_MILEAGE = 1            //greedy solution obtained with extra mileage heuristic
};

enum tsp_instance_refining_sol_type_t{
    TSP_NO_REFINING = -1,        //no refining heuristic is applied after the greedy solution
    TSP_2OPT = 0              //refining heuristic based on 2-opt moves
};

enum tsp_solution_type_t {
    TSP_IMPL_PERMUTATION = 0,   // TOUR REPRESENTATION: tour[i] = j MEANS THE i-TH VERTEX IN THE TOUR IS j
    TSP_IMPL_SUCCESSOR = 1      // SUCCESSOR REPRESENTATION : successor[i] = j MEANS THE SUCCESSOR OF i IN THE TOUR IS j
};

enum tsp_extra_mileage_init_type_t{
    TSP_LONGEST_EDGE = 0,       // NAIVE INITIALIZATION OF THE M-CYCLE
    TSP_CONVEX_HULL = 1         // SMARTER INITIALIZATION OF THE M-CYCLE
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

enum tsp_plot_type_t{
    TSP_PLOT_STATIC, // just plot the solution, no intecartivity
    TSP_PLOT_INTERACTIVE //this will be zoomable and resizable on close_plot(), the program will halt in the meantime
};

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


enum tsp_instance_greedy_sol_type_t parse_greedy_sol_type(const char* str);

#endif  /* ERRORS_H_ */