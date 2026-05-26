#ifndef ERRORS_H_
#define ERRORS_H_

#include "terminal.h"
#include <stdio.h>

enum tsp_instance_greedy_sol_type_t{
    TSP_NEAREST_NEIGHBOR = 0,       //greedy solution obtained with nearest neighbor heuristic
    TSP_EXTRA_MILEAGE = 1,          //greedy solution obtained with extra mileage heuristic
    TSP_GRASP_NN = 2,               //grasp_nn
};

enum tsp_instance_refining_sol_type_t{
    TSP_NO_REFINING = -1,        //no refining heuristic is applied after the greedy solution
    TSP_2OPT = 0,                //refining heuristic based on 2-opt moves
    TSP_VNS = 1,         //refining heuristic based on VNS
    TSP_TABOO = 2,               //refining heuristic based on taboo search
    TSP_GEN_ALG = 3,              //refining heuristic based on genetic algorithm
    TSP_HEXALY = 4               //Hexaly solver
};

enum tsp_extra_mileage_init_type_t{
    TSP_LONGEST_EDGE = 0,       // NAIVE INITIALIZATION OF THE M-CYCLE
    TSP_CONVEX_HULL = 1,        // SMARTER INITIALIZATION OF THE M-CYCLE
    TSP_GENETIC_ALG = 2
};

enum tsp_loglevel_t {           // ERRORS ARE LOGGED INDEPENDENTLY OF LOGLEVEL BECAUSE THEY DEPEND ON DEBUG LEVEL
    TSP_LOG_SILENT = -1,        // NO EXTRA LOGS (ONLY OPENS GNU PLOT OR WRITES A FILE,...)
    TSP_LOG_WARNING = 0,        // ONLY LOGS WARNINGS
    TSP_LOG_RESULTS = 1,        // LOGS ALSO RESULTS (WHETHER CHECK TOUR ARE CONSITENT, LOGS SOLUTIONS,...)
    TSP_LOG_INFO = 2            // LOGGIN IS MY PASSION
};

enum tsp_debuglevel_t {
    _DIE = -1,                  // NO DEBUG
    _NO_DEBUG = _DIE,           // ALIAS
    TSP_DEBUG_BASIC = 0,        // ONLY CHECKS THAT IF THEY FAIL STOP THE PROGRAM
    TSP_DEBUG_CAREFULL = 1,     // CONTROLS NUMERICAL CORRECTNESS OF METHODS 
    TSP_DEBUG_PEDANTIC = 2      // I LOVE DEBUGGING
};

enum tsp_plot_type_t{
    TSP_PLOT_STATIC, // just plot the solution, no intecartivity
    TSP_PLOT_INTERACTIVE //this will be zoomable and resizable on close_plot(), the program will halt in the meantime
};


enum tsp_instance_greedy_sol_type_t parse_greedy_sol_type(const char* str);
enum tsp_instance_refining_sol_type_t parse_refining_sol_type(const char* str);
void tsp_print_header(enum  tsp_loglevel_t log_level );

#endif  /* ERRORS_H_ */