#include <stdio.h>
#include "tsp.h"

void test_plotting();


int main() {
    //testing the plotting by genertion a circle of points and a tour that goes through them in order
    test_plotting();
    return 0;
}



void test_plotting() {
    int n = 314;
    tsp_instance_t instance;
    instance.n_vertex = n;
    instance.points = malloc(n * sizeof(vertex_t));
    for (int i = 0; i < n; i++) {
        instance.points[i].x = cos(2 * 3.141592653589793 * i / n);
        instance.points[i].y = sin(2 * 3.141592653589793 * i / n);
    }
    tsp_solution_t solution;
    solution.n_vertex = n;
    solution.tour = malloc(n * sizeof(int));
    for (int i = 0; i < n; i++) {
        solution.tour[i] = i;
    }
    solution.cost = 2 * 3.14; // approssimazione del costo del tour 
    plot_tsp_solution(&instance, &solution);
    free(instance.points);
    free(solution.tour);
}