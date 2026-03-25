#include "enums.h"
#include "tsp.h"

enum tsp_instance_greedy_sol_type_t parse_greedy_sol_type(const char* str){
    if(strcmp(str, "nn") == 0) return TSP_NEAREST_NEIGHBOR;
    if(strcmp(str, "em") == 0) return TSP_EXTRA_MILEAGE;
    tsp_die(__TSP_NO_DEBUG, 1, "Invalid greedy solution type: %s\n", str);
    return -1; // to silence compiler warning
}
