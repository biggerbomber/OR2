#include "tsp.h"

void __int_check_tour_perm(tsp_instance_t* instance, tsp_solution_t* solution){

    if(DEBUG==__TSP_NO_DEBUG){return;} //IF DEBUG LEVEL IS TOO LOW SKIP ALL CHECKS
    
    tsp_die(TSP_DEBUG_BASIC,solution->n_vertex != instance->n_vertex, "Incosistent number of vertices between instance and solution\n");
    tsp_die(TSP_DEBUG_CAREFULL,!instance || !solution || !instance->points || !solution->data, "Invalid input to __int_check_tour_perm\n");
    tsp_die(TSP_DEBUG_BASIC,solution->type != TSP_IMPL_PERMUTATION, "Invalid solution type for __int_check_tour_perm. Expected TSP_IMPL_PERMUTATION.\n");

    int* visited = (int *)calloc(instance->n_vertex, sizeof(int));
    tsp_die(TSP_DEBUG_BASIC,!visited,"Memory allocation failed for visited array.\n");
    
    
    for(int i=0 ; i< instance->n_vertex; i++){
        int curr = solution->tour[i];
        
        // checks whether the index is valid to avoid going out of bounds
        tsp_die(TSP_DEBUG_BASIC,curr < 0 || curr >= instance->n_vertex, "Invalid tour vertex index\n");

        // we label the node as visited
        visited[curr]++;
        tsp_die(TSP_DEBUG_CAREFULL, visited[curr] > 1, "Visited a Node twice\n");
    }

    tsp_die(TSP_DEBUG_CAREFULL,fabs(compute_cost_tour(instance,solution) - solution->cost) > EPSILON, "Cost mismatch between instance and solution!\n");

    for(int i=0 ; i< instance->n_vertex; i++){
        tsp_die(TSP_DEBUG_CAREFULL,visited[i]!=1,"Found Unvisited Nodes!\n");
    }

    free(visited);
    visited = NULL;

    tsp_log(TSP_LOG_RESULTS,"Check OK!\n");
}


void __int_check_tour_succ(tsp_instance_t* instance, tsp_solution_t* solution){
    if(DEBUG==__TSP_NO_DEBUG){return;} //IF DEBUG LEVEL IS TOO LOW SKIP ALL CHECKS
    
    tsp_die(TSP_DEBUG_CAREFULL, !instance || !solution || !instance->optimal_solution.successors || !instance->points || !solution->data, "Invalid input to check_tour\n");
    tsp_die(TSP_DEBUG_BASIC,    solution->n_vertex != instance->n_vertex,                       "Inconsistent number of vertices between instance and solution\n");
    tsp_die(TSP_DEBUG_BASIC,    solution->type != TSP_IMPL_SUCCESSOR,                           "Invalid solution type for __int_check_tour_succ. Expected TSP_IMPL_SUCCESSOR.\n");

    int* visited = (int *)calloc(instance->n_vertex, sizeof(int));
    tsp_die(TSP_DEBUG_BASIC,    !visited,"Memory allocation failed for visited array.\n");
    
    
    int current = 0; //starting node
    for(int i=0 ; i< instance->n_vertex; i++){
        visited[current]++;
        tsp_die(TSP_DEBUG_CAREFULL,visited[current]!=1,"A node was visited more than once!\n");
        current=solution->successors[current];
    }

    for(int i=0 ; i< instance->n_vertex; i++){
        tsp_die(TSP_DEBUG_CAREFULL,visited[i]!=1,"Found Unvisited Nodes!\n");
    }

    tsp_die(TSP_DEBUG_CAREFULL,current!=0,"Not a Tour: Last node's successor is not the starting node!\n");
    
    double a =compute_cost_tour(instance,solution);
    tsp_die(TSP_DEBUG_CAREFULL,fabs(a - solution->cost) > EPSILON, "Cost mismatch between instance and solution!\n");

    for(int i=0 ; i< instance->n_vertex; i++){
        tsp_die(TSP_DEBUG_CAREFULL,visited[i]!=1,"Found Unvisited Nodes!\n");
    }

    free(visited);
    visited = NULL;

    tsp_log(TSP_LOG_RESULTS,"Check OK!\n");
}

//maybe add a way to stop to some errors
//HAS TO CHECK FOR DISCONNECTED COMPONENTS (maybe change tour DS into a successor DS)
void check_tour(tsp_instance_t* instance, tsp_solution_t* solution){
    tsp_die(TSP_DEBUG_CAREFULL, !instance || !solution || !instance->points || !solution->successors, "Invalid input to check_tour\n");
    
    switch (solution->type)
    {    
    case TSP_IMPL_PERMUTATION:
        __int_check_tour_perm(instance, solution);
        break;
    case TSP_IMPL_SUCCESSOR:
        __int_check_tour_succ(instance, solution);
        break;
    default:
        tsp_die(TSP_DEBUG_BASIC, 1, "Invalid solution type for check_tour.\n");
        break; 
    }
}

void check_optimal_tour(tsp_instance_t* instance){
    check_tour(instance, &instance->optimal_solution);
}

double compute_cost_partial_tour(tsp_instance_t* instance, tsp_solution_t* solution){
    tsp_die(TSP_DEBUG_BASIC, !instance || !instance->points || !solution || !solution->data,    "Invalid arguments for compute cost partial tour function!\n");
    tsp_die(TSP_DEBUG_CAREFULL, !instance->n_vertex || !solution->n_vertex,                     "Instance or solution is empty!\n");
    
    int current_node = 0; // We can safely start from node 0
    int start_node = current_node;

    double cost=0;

    for (int i= 0; i< solution->n_vertex; i++){
        if(solution->successors[i] > 0 && solution->successors[i] < instance->n_vertex){
           current_node = start_node = i;
           break;
        }
    }

    for (int i = 0; (i < solution->n_vertex + 1 && current_node != start_node) ||(i==0); i++) {
        int idx = current_node;
        tsp_die(TSP_DEBUG_BASIC,idx < 0 || idx >= instance->n_vertex,"Error: Tour vertex index out of bounds at position %d. Got %d, but expected between 0 and %d.\n", i, idx, instance->n_vertex - 1);

        cost+=dist(current_node,solution->successors[current_node], instance);
        
        current_node = solution->successors[current_node];
    }

    tsp_die(TSP_DEBUG_BASIC, fabs(cost-solution->cost)>EPSILON,"INCOMPATIBLE COST VALUES: %f, %f \n",cost,solution->cost );
    
    return cost;
}

