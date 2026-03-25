#include "tsp.h"




void start_timer(tsp_instance_t* instance){
    tsp_log(TSP_LOG_INFO, "Starting timer...\n");
    if(instance->start_time_sec != 0){tsp_log(TSP_LOG_WARNING, "Timer already started! Restarting timer...\n");}
    
    instance->start_time_sec = (double)time(NULL);
}

void reset_timer(tsp_instance_t* instance){
    tsp_log(TSP_LOG_INFO, "Resetting timer...\n");
    instance->start_time_sec = 0;
}

int is_time_expired(tsp_instance_t* instance){
    if(instance->timelimit_sec < 0) return 0; // time is unlimited

    double current_time_sec = (double)time(NULL);
    return (current_time_sec - instance->start_time_sec) >= instance->timelimit_sec;
}



//computes euclidian distance for points in R^2 (with rounding to the nearest integer as specified by TSPLIB95)
//this is slow
//this will be the bottle neck
//maybe use a matrix of distances to speed up
// _cost[i*n+j] will be the cost of the arc i->j
double euclidean_distance(vertex_t a, vertex_t b){
    return (int)(sqrt((a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y))+0.5)+0.0;
} 

double dist(int a, int b, tsp_instance_t* instance){
    tsp_die(TSP_DEBUG_CAREFULL,!instance || !instance->points , "Instance must be valid to return distance\n");

    if(instance->_distances==NULL || !IS_DISTANCES_ENABLED){
        return euclidean_distance(instance->points[a], instance->points[b]);
    }
    else{
        return instance->_distances[a*instance->n_vertex+b];
    }
    
}

double compute_cost_optimal_tour(tsp_instance_t* instance){
    return compute_cost_tour(instance, &instance->optimal_solution);
}

double __int_compute_cost_tour_perm(tsp_instance_t* instance, tsp_solution_t* solution){
    tsp_die(TSP_DEBUG_CAREFULL,!instance || !solution || !instance->points || !solution->data, "Invalid input to __int_compute_cost_tour_perm\n");
    tsp_die(TSP_DEBUG_BASIC,solution->type != TSP_IMPL_PERMUTATION, "Invalid solution type for __int_compute_cost_tour_perm. Expected TSP_IMPL_PERMUTATION.\n");

    double real_cost = 0;
    int n = solution->n_vertex;

    for(int i=0 ; i< n; i++){
        real_cost += dist(solution->tour[i],solution->tour[(i+1)%n], instance);
    }

    tsp_log(TSP_LOG_RESULTS,"Cost tour: %lf!\n", real_cost);
    return real_cost;
}

double __int_compute_cost_tour_succ(tsp_instance_t* instance, tsp_solution_t* solution){
    tsp_die(TSP_DEBUG_CAREFULL,!instance || !solution || !instance->points || !solution->data, "Invalid input to __int_compute_cost_tour_succ\n");
    tsp_die(TSP_DEBUG_BASIC,solution->type != TSP_IMPL_SUCCESSOR, "Invalid solution type for __int_compute_cost_tour_succ. Expected TSP_IMPL_SUCCESSOR.\n");

    double real_cost = 0;
    int n = solution->n_vertex;

    for(int i=0 ; i< n; i++){
        real_cost += dist(i,solution->successors[i], instance);
    }

    tsp_log(TSP_LOG_RESULTS,"Cost tour: %lf!\n", real_cost);
    return real_cost;
}


double compute_cost_tour(tsp_instance_t* instance, tsp_solution_t* solution){
    tsp_die(TSP_DEBUG_CAREFULL,!instance || !solution || !instance->points || !solution->data, "Invalid input to compute_cost_tour\n");

    switch (solution->type)
    {
    case TSP_IMPL_PERMUTATION:
        return __int_compute_cost_tour_perm(instance, solution);
    case TSP_IMPL_SUCCESSOR:
        return __int_compute_cost_tour_succ(instance, solution);
    default:
        tsp_die(TSP_DEBUG_BASIC, 1, "Invalid solution type for compute_cost_tour.\n");
        return PLUS_INF;
    }
}



void compute_distances_matrix(tsp_instance_t* instance){
    tsp_log(TSP_LOG_INFO, "Computing distances matrix...\n");
    tsp_die(TSP_DEBUG_BASIC,(!instance),"Invalid parameters!\n");
    if(instance->_distances){tsp_log(TSP_LOG_WARNING,"_distances field is not null: recomputing\n"); free(instance->_distances);}
    //instance is correctly defined while _distances is null

    int n = instance->n_vertex;

    instance->_distances=(double*)malloc(n * n * sizeof(double));
    tsp_die(TSP_DEBUG_BASIC, !instance->_distances,"Memory allocation for _distances failed!\n");
    
    for(int i =0; i<n; i++){
        for(int j=0; j<=i; j++){
            if(i==j) instance->_distances[i*n+j] = 0;
            else{
                double d = euclidean_distance(instance->points[i], instance->points[j]); //since we have a simmetric matrix
                instance->_distances[i*n+j]=d;
                instance->_distances[j*n+i]=d; 
            }
        }
    }
}