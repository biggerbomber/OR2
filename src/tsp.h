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

#include "errors.h"


#define VERBOSE 10          // FROM 0 TO 10, 0 IS NO PRINTING,   10 PRINTS EVERYTHING
#define DEBUG   10          // FROM 0 TO 10, 0 NO CHECKS,        10 MAKES THE MOST ADDITIONAL CHECKS
//maybe add debug levels
#define EPSILON 1e-6        // CONSTANT USED FOR NUMERICAL TOLERANCE
#define STD_TIMELIMIT 3600  // 1 HOUR IN SECONDS IS THE STANDARD TIME LIMIT FOR AN ISTANCE

#define TSP_DATA_FOLDER "../tsp_data/"
#define TSP_ISTANCE_SUFFIX ".tsp"
#define TSP_SOLUTION_SUFFIX ".opt.tour"


typedef struct {
    double x;
    double y;
} vertex_t;


typedef struct {
    int n_vertex;          
    vertex_t* points;

    double timelimit_sec; // -1 THE TIME IS UNLIMITED
} tsp_instance_t;


typedef struct {
    int n_vertex;          
    int* tour;            // tour[i] = j MEANS THE i-TH VERTEX IN THE TOUR IS j
    double cost;
} tsp_solution_t;


// Check whether the solution is a valid tour and whether the cost is correct
// Returns 0 if the tour is valid and the cost is correct, otherwise returns a non-zero value.
int check_tour(tsp_instance_t* instance, tsp_solution_t* solution);

// Plot the solution using Gnuplot
void plot_tsp_solution(const tsp_instance_t *inst, const tsp_solution_t *sol);


// Load TSP instance / solution from file knowing the problem name.
// the file format is expected to be TSPLIB95 compliant.
// Returns 0 on success, non-zero on failure. 
int load_tsp_instance(tsp_instance_t* instance, const char* problem_name);
int load_tsp_instance_solution(tsp_instance_t* instance, tsp_solution_t* solution, const char* problem_name);

// Free memory allocated for TSP instance / solution
void free_tsp_instance(tsp_instance_t* instance);
void free_tsp_solution(tsp_solution_t* solution);

double euclidian_distance(vertex_t a, vertex_t b);


#endif  /* TSP_H_ */