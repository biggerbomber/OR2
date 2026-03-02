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
#define EPSILON 1e-6        // CONSTANT USED FOR NUMERICAL TOLERANCE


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

#endif  /* TSP_H_ */