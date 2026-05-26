#include "enums.h"
#include "tsp.h"

enum tsp_instance_greedy_sol_type_t parse_greedy_sol_type(const char* str){
    if(strcmp(str, "nn") == 0) return TSP_NEAREST_NEIGHBOR;
    if(strcmp(str, "em") == 0) return TSP_EXTRA_MILEAGE;
    if(strcmp(str, "grasp_nn") == 0) return TSP_GRASP_NN;
    tsp_die(_DIE, 1, "Invalid greedy solution type: %s\n", str);
    return -1; // to silence compiler warning
}

enum tsp_instance_refining_sol_type_t parse_refining_sol_type(const char* str){
    if(strcmp(str, "none") == 0) return TSP_NO_REFINING;
    if(strcmp(str, "2opt") == 0) return TSP_2OPT;
    if(strcmp(str, "vns") == 0) return TSP_VNS;
    if(strcmp(str, "taboo") == 0) return TSP_TABOO;
    if(strcmp(str, "gen_alg") == 0) return TSP_GEN_ALG;
    if(strcmp(str, "hexaly") == 0) return TSP_HEXALY;
    tsp_die(_DIE, 1, "Invalid refining solution type: %s\n", str);
    return -1; // to silence compiler warning
}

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
