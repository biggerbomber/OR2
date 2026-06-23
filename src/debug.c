#include "tsp.h"

int _check_tour_perm(tsp_instance_t* instance, tsp_solution_t* solution){

    tsp_die(_DIE,!instance || !solution || !instance->points || !solution->tour, "Invalid input to __int_check_tour_perm\n");
    tsp_die(_DIE ,solution->n_vertex != instance->n_vertex, "Incosistent number of vertices between instance and solution: %i, %i\n", solution->n_vertex, instance->n_vertex);

    int* visited = (int *)safe_calloc(instance->n_vertex, sizeof(int));
    tsp_die(_DIE,!visited,"Memory allocation failed for visited array.\n");
    
    
    for(int i=0 ; i< instance->n_vertex; i++){
        int curr = solution->tour[i];
        
        // checks whether the index is valid to avoid going out of bounds
        tsp_die(_DIE,curr < 0 || curr >= instance->n_vertex, "Invalid tour vertex index\n");

        // we label the node as visited
        visited[curr]++;
        tsp_die(_DIE, visited[curr] > 1, "Visited a Node twice\n");
    }

    tsp_die(_DIE,fabs(compute_cost_tour(instance,solution) - solution->cost) > EPSILON, "Cost mismatch between instance and solution!\n");

    for(int i=0 ; i< instance->n_vertex; i++){
        tsp_die(_DIE,visited[i]!=1,"Found Unvisited Nodes!\n");
    }

    free(visited);
    visited = NULL;

    tsp_log(TSP_LOG_INFO,"Check OK!\n");
    return 0;
}

//maybe add a way to stop to some errors
//HAS TO CHECK FOR DISCONNECTED COMPONENTS (maybe change tour DS into a successor DS)
int check_tour(tsp_instance_t* instance, tsp_solution_t* solution){
    tsp_die(TSP_DEBUG_CAREFULL, !instance || !solution || !instance->points || !solution->tour, "Invalid input to check_tour\n");
    return  _check_tour_perm(instance, solution);
}

int check_optimal_tour(tsp_instance_t* instance){
    return check_tour(instance, &instance->optimal_solution);
}

double compute_cost_partial_tour(tsp_instance_t* instance, tsp_solution_t* solution, int m){
    tsp_die(TSP_DEBUG_BASIC, m<1, "Can't compute a partial tour of size 0!\n");
    tsp_die(TSP_DEBUG_BASIC, m>instance->n_vertex || m>solution->n_vertex, "Invalid m argument in compute_cost_partial_tour!\n");

    int out =   solution->tour[0]; //the arc we compute is out->in
    int in  =   -1;
    double cost = 0.0;

    for(int i = 1; i<m; i++){
        in = solution->tour[i];

        cost+=dist(out,in,instance);

        out=in;
    }

    cost+=dist(out,solution->tour[0],instance);

    tsp_die(TSP_DEBUG_BASIC, cost<EPSILON && m>2, "Partial cost 0 in compute_cost_partial_tour!\n");

    return cost;
}
