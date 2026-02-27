#ifndef TSP_H_
#define TSP_H_

#include <stdio.h>
#include <stdlib.h>
#include <math.h>


#define VERBOSE 10 // FROM 0 TO 10, 0 IS NO PRINTING,   10 PRINTS EVERYTHING
#define DEBUG   10 // FROM 0 TO 10, 0 NO CHECKS,        10 MAKES THE MOST ADDITIONAL CHECKS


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

#endif  /* TSP_H_ */