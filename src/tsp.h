//compatability reasons between win and linux
#ifdef _WIN32 
    #define popen _popen
    #define pclose _pclose
#endif

#ifndef TSP_H_
#define TSP_H_

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>
#include <string.h>
#include <time.h>
#include <stdarg.h>
#include <unistd.h>

#include "enums.h"


#define VERBOSE TSP_LOG_SILENT          // LOG LEVEL USED DURING THE EXECUTION
#define DEBUG   _NO_DEBUG // DEBUG LEVEL USED DURING THE EXECUTION
#define IS_DISTANCES_ENABLED 1      // DISABLES THE USE OF _DISTANCES MATRIX IF SET TO 0
#define PLOT_PRINT_LABELS 0           // ENABLES THE PRINTING OF VERTEX LABELS IN THE PLOT IF SET TO 1

#define EPSILON 1e-6                // CONSTANT USED FOR NUMERICAL TOLERANCE
#define STD_TIMELIMIT 3600          // 1 HOUR IN SECONDS IS THE STANDARD TIME LIMIT FOR AN ISTANCE
#define PLUS_INF INFINITY           // CONSTANT FOR +INFINITY (of type float, when assigned to a type double var the compiler performs the type promotion without loss of information)
#define MINUS_INF -INFINITY         // CONSTANT FOR -INFINITY
#define RANDOM_BOARD_SIZE 10000

#define TSP_DATA_FOLDER "./tsp_data/"
#define TSP_INSTANCE_SUFFIX ".tsp"
#define TSP_SOLUTION_SUFFIX ".opt.tour"


typedef struct {
    double x;
    double y;
} vertex_t;

typedef struct {
    int n_vertex;          
    double cost;

    int* tour; // tour[i] = j MEANS THE i-TH VERTEX IN THE TOUR IS j
} tsp_solution_t;


typedef struct {
    int n_vertex;          
    vertex_t* points;

    double* _distances; // _cost[i*n+j] will be the cost of the arc i->j

    int generate_randomly; // flag to indicate if the instance is generated randomly
    enum tsp_instance_greedy_sol_type_t greedy_sol_type; 
    enum tsp_instance_refining_sol_type_t refining_sol_type;


    double timelimit_sec; // -1 THE TIME IS UNLIMITED
    double start_time_sec;
    double fraction_time_for_greedy_sol; // fraction of the time limit to be used for the greedy solution, the remaining will be used for the refining heuristic


    tsp_solution_t optimal_solution; 

    int seed; // seed used for random instance generation, 0 if not generated randomly

    //plotting stuff
    FILE* gnuplotPipe; // pipe used for plotting with gnuplot
    char plot_filepath[64]; // path of the temporary file used for plotting
    enum tsp_plot_type_t pt;


    FILE* gnuplotCostPipe; 
    char cost_plot_filepath[64]; 
    double cost_iteration; // used for plotting the cost evolution in VNS
          
} tsp_instance_t;


//Life Cycle functions of instance/solution
void init_instance(tsp_instance_t* instance);
void init_solution(tsp_solution_t* solution);
void free_tsp_instance(tsp_instance_t* instance);
void free_tsp_solution(tsp_solution_t* solution);

// Load TSP instance / solution from file knowing the problem name.
// the file format is expected to be TSPLIB95 compliant.
void load_tsp_instance(tsp_instance_t* instance, const char* problem_name);
void load_tsp_instance_solution(tsp_instance_t* instance, tsp_solution_t* solution, const char* problem_name);

//Fills the istance with random vertexs
//the random positions of the instances are generated in the range [0, RANDOM_BOARD_SIZE]
void generate_random_instance(tsp_instance_t* instance);

void copy_solution(tsp_solution_t* dest, tsp_solution_t* src);

//################ Helper functions ###################################


//starts a timer on the istance, the timelimit is set on the istance initialization
void start_timer(tsp_instance_t* instance);
void reset_timer(tsp_instance_t* instance);
int  is_time_expired(tsp_instance_t* instance);

//general function for calculating euclidean distance between 2 vertices
double euclidean_distance(vertex_t a, vertex_t b);

//function for calculating the distance (euclidian in this case) between two points of a particulare an istance (in position a and b)
double dist(int a, int b, tsp_instance_t* instance);

//given an instance and its associated tour, computes the cost of the tour
double compute_cost_optimal_tour(tsp_instance_t* instance);
double compute_cost_tour(tsp_instance_t* instance, tsp_solution_t* solution);

//given an istance of a tsp problem it computes its distance matrix and saves it in its field _distances.
void compute_distances_matrix(tsp_instance_t* instance);


//######################### Plotting functions ############################

// Plot the solution using Gnuplot
//this initialize the window and the plot settings, it has to be called before plotting any solution
void init_plot(tsp_instance_t* instance, enum tsp_plot_type_t pt);
//this function removes the temporary file used for plotting. 
void close_plot(tsp_instance_t* instance);

int is_plot_open(const tsp_instance_t* instance);

//these functions overwrite the current plot with the new one
void plot_tsp_optimal_solution(const tsp_instance_t *inst);
void plot_tsp_solution(const tsp_instance_t *inst, const tsp_solution_t *sol);

// Add these function prototypes in the Plotting functions section:
void init_cost_plot(tsp_instance_t* instance);
void add_cost_point(tsp_instance_t* instance, double current_cost, double best_cost);
void close_cost_plot(tsp_instance_t* instance);


//############################################ CONSTRUCTION HEURISTICS #################################################

//greedy construction: nearest_neighbor iterating over all starting nodes and finding the best solution
void nearest_neighbor_heuristic(tsp_instance_t* instance, tsp_solution_t* solution);

//greedy randomized adaptive search procedure with as base nn heuristic
void grasp_nearest_neighbor_heuristic(tsp_instance_t* instance, tsp_solution_t* solution, int k);

//greedy construction: takes as input an istance and calculates the extra mileage solution for that istance, the initial m-cycle is calculated internally
void extra_mileage_heuristic(tsp_instance_t* instance, tsp_solution_t* solution, enum tsp_extra_mileage_init_type_t init_type);

void patching_heuristic(tsp_instance_t* instance, tsp_solution_t* solution, int * succ, int * comp, int ncomp);

//############################################ REFINING HEURISTICS #################################################

void refining_heuristic_2opt(tsp_instance_t* instance, tsp_solution_t* solution);

//############################################ METAHEURISTICS #################################################

void vns(tsp_instance_t* instance, tsp_solution_t* solution, int max_no_improv, int max_no_improv_perturb, int k_max);

void genetic_algorithm(tsp_instance_t* instance, tsp_solution_t* champion, int population_size, int n_generations);

void taboo_search(tsp_instance_t* instance, tsp_solution_t* solution,int min_taboo_tenure, int max_taboo_tenure, double slope);

void simulated_annealing(tsp_instance_t* instance, tsp_solution_t* solution, int hotstart);

//############################################ EXACT SOLVERS #################################################

int TSPoptDynamicBrancandCut(tsp_instance_t *inst, double* best_lb, int hotstart);

int TSPoptBendersCycle(tsp_instance_t *inst, tsp_solution_t *solution, double* best_lb, int hotstart);

//############################################ MATHEURISTICS  #################################################

void hard_fixing(tsp_instance_t* inst, tsp_solution_t* solution, double p);

void local_branching(tsp_instance_t* instance, tsp_solution_t* solution, int k, int step_size);
int generate_performance_profile(const char* group);

#ifdef __cplusplus
extern "C" {
#endif
void solve_hexaly(tsp_instance_t* instance, tsp_solution_t* solution);
#ifdef __cplusplus
}
#endif

//############################ Test Suite ##########################################
void run_test_suite(void);

//############################ Debugging functions #################################

// Check whether the solution is a valid tour and whether the cost is correct
// Explodes if false
int check_optimal_tour(tsp_instance_t* instance);
int check_tour(tsp_instance_t* instance, tsp_solution_t* solution);
double compute_cost_partial_tour(tsp_instance_t* instance, tsp_solution_t* solution, int m);


//dies if the boolean condition is true and the debug level is high enough, otherwise does nothing
#define tsp_die(debug_level,boolean, ...) do { \
    if(DEBUG >= debug_level && (boolean)) { \
        printf(_PAINT(COLOR_BOLD COLOR_RED, "[ERROR]: ")); \
        printf(__VA_ARGS__); \
        assert(0); \
        exit(1);\
    } \
} while(0)


//logs the error string if the log level is high enough, otherwise does nothing
static inline void tsp_log(enum tsp_loglevel_t log_level, const char *error_str, ...) {
    if (VERBOSE >= log_level) {
        tsp_print_header(log_level);
        va_list args;

        va_start(args, error_str);
        vprintf(error_str, args);
        va_end(args);
    }
}

static inline void* safe_malloc(size_t size) {
    void* ptr = malloc(size);
    if (!ptr && size > 0) {
        fprintf(stderr, "[ERROR] Memory allocation failed for %zu bytes\n", size);
        exit(1);
    }
    return ptr;
}

static inline void* safe_calloc(size_t num, size_t size) {
    void* ptr = calloc(num, size);
    if (!ptr && size > 0 && num > 0) {
        fprintf(stderr, "[ERROR] Memory allocation failed for %zu items of %zu bytes\n", num, size);
        exit(1);
    }
    return ptr;
}

#endif  /* TSP_H_ */
