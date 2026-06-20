#include "tsp.h"



void _swap_array_pos(int* array, int a, int b){ //funny xor gemini solution lol
    if (a == b) return; //no swap needed (also a^b=0 if a=b)
    array[a] ^= array[b];
    array[b] ^= array[a];
    array[a] ^= array[b];
}

// return 0 if no swap was done, 1 if the optimal solution was updated
int _update_incumbent(tsp_instance_t * instance, tsp_solution_t* candidate) {
    tsp_die(TSP_DEBUG_BASIC, !instance || !candidate, "Invalid input to __int_swap_if_new_optimal_found\n");

    //use epsilon
    if (!(candidate->cost < instance->optimal_solution.cost - EPSILON)) return 0;

    check_tour(instance, candidate);

    copy_solution(&instance->optimal_solution, candidate);

    return 1; 
}

double  _compute_delta_2opt(tsp_instance_t* instance, tsp_solution_t* solution, int idx_a, int idx_b){
    tsp_die(TSP_DEBUG_BASIC, !instance || !instance->points || !solution->tour,    "Invalid input to __int_compute_delta_2opt\n");
    tsp_die(TSP_DEBUG_BASIC, idx_a < 0 || idx_b < 0 || idx_a >= solution->n_vertex || idx_b >= solution->n_vertex, "Invalid indices for __int_compute_delta_2opt\n");

    int n = solution->n_vertex;

    int a      = solution->tour[idx_a];
    int b      = solution->tour[idx_b%n]; //wrap around to the start of the tour
    int a_next = solution->tour[(idx_a+1)%n];
    int b_next = solution->tour[(idx_b+1)%n];

    return    dist(a, b, instance) 
            + dist(a_next, b_next, instance) 
            - dist(a, a_next, instance) 
            - dist(b, b_next, instance);
}

void _find_best_2opt_move(tsp_instance_t* instance, tsp_solution_t* solution, int * idx_a_out, int * idx_b_out, double* delta_out, int* taboo_list, int epoch, int taboo_tenure){
    tsp_die(TSP_DEBUG_BASIC, !instance || !instance->points || !solution->tour,    "Invalid input to __int_find_best_2opt_move\n");
    tsp_die(TSP_DEBUG_BASIC, !idx_a_out || !idx_b_out || !delta_out,               "Output parameters cannot be null in __int_find_best_2opt_move\n");

    tsp_die(TSP_DEBUG_BASIC, taboo_list && (epoch < 0 || taboo_tenure < 0), "Invalid parameters for taboo search in __int_find_best_2opt_move\n");

    int do_taboo = (taboo_list != NULL);
    tsp_die(TSP_DEBUG_BASIC, do_taboo && (epoch < 0 || taboo_tenure < 0), "Invalid parameters for taboo search in __int_find_best_2opt_move\n");

    double best_delta = PLUS_INF;
    int best_a_idx = -1;
    int best_b_idx = -1;

    int n = solution->n_vertex;


    for(int idx_a=0; idx_a<n-3; idx_a++){
        for(int idx_b=idx_a+2; idx_b<n-1; idx_b++){ 

            int node_a = solution->tour[idx_a];
            int node_a_next = solution->tour[(idx_a+1)%n];
            int node_b = solution->tour[idx_b];
            int node_b_next = solution->tour[(idx_b+1)%n];
            //check if the move is taboo

            if(  do_taboo && (epoch - taboo_list[node_a] < taboo_tenure ||
                epoch - taboo_list[node_a_next] < taboo_tenure ||
                epoch - taboo_list[node_b] < taboo_tenure ||
                epoch - taboo_list[node_b_next] < taboo_tenure)){
                tsp_log(TSP_LOG_INFO, "Move (%4d, %4d)->(%4d, %4d) is taboo. Skipping it.\n", 
                    node_a, node_a_next, node_b, node_b_next);
                continue; //move is taboo skip it
            }
            


            double delta = _compute_delta_2opt(instance, solution, idx_a, idx_b);

            if(delta < best_delta){
                best_delta = delta;
                best_a_idx = idx_a;
                best_b_idx = idx_b;
            }
        }
    }

    //case idx == n-1
    int idx_b = n-1;
    for(int idx_a = 1; idx_a<n-2; idx_a++){

        int node_a = solution->tour[idx_a];
        int node_a_next = solution->tour[(idx_a+1)%n];
        int node_b = solution->tour[idx_b];
        int node_b_next = solution->tour[(idx_b+1)%n];
        //check if the move is taboo
        if( do_taboo && (epoch - taboo_list[node_a] < taboo_tenure ||
            epoch - taboo_list[node_a_next] < taboo_tenure ||
            epoch - taboo_list[node_b] < taboo_tenure ||
            epoch - taboo_list[node_b_next] < taboo_tenure)){
            tsp_log(TSP_LOG_INFO, "Move (%4d, %4d)->(%4d, %4d) is taboo. Skipping it.\n", 
                node_a, node_a_next, node_b, node_b_next);
            continue; //move is taboo skip it
        }

        double delta = _compute_delta_2opt(instance, solution, idx_a, idx_b);
          
        if(delta < best_delta){
            best_delta = delta;
            best_a_idx = idx_a;
            best_b_idx = idx_b;
        }
    }


    //output the best move found
    *idx_a_out = best_a_idx;
    *idx_b_out = best_b_idx;
    *delta_out = best_delta;

    //update taboo list
    if(do_taboo && best_a_idx != -1){
        taboo_list[solution->tour[best_a_idx]] = epoch;
    }
}



void _apply_2opt_move(tsp_instance_t* instance,tsp_solution_t* solution, int idx_a, int idx_b, double delta){
    tsp_die(TSP_DEBUG_BASIC, !instance || !instance->points || !solution->tour,    "Invalid input to __int_apply_2opt_move\n");
    tsp_die(TSP_DEBUG_BASIC, idx_a < 0 || idx_b < 0 || idx_a >= solution->n_vertex || idx_b >= solution->n_vertex, "Invalid indices for __int_apply_2opt_move\n");

    int n = solution->n_vertex;

    //reverse the segment between idx_a+1 and idx_b
    for(int i=0; i<=(idx_b-idx_a-1)/2; i++){
        int pos_a = (idx_a+1+i)%n;
        int pos_b = (idx_b-i)%n;
        _swap_array_pos(solution->tour, pos_a, pos_b);
    }

    //update the cost of the optimal solution
    solution->cost += delta;
}


//to be applied to a single solution not only incumbment
void refining_heuristic_2opt(tsp_instance_t* instance, tsp_solution_t* solution){
    tsp_log(TSP_LOG_INFO, "Starting 2-opt Refining Heuristic...\n");

    tsp_die(TSP_DEBUG_BASIC, !instance || !instance->points || !solution || !solution->tour, "Invalid input to refining_heuristic_2opt\n");
    tsp_die(TSP_DEBUG_CAREFULL, check_tour(instance,solution), "Solution passed is not valid");
   
    double  delta   = PLUS_INF;
    int     epoch = 0; // used to limit the number of plots 1/10 will be submitted
    //int     n       = solution->n_vertex;

    if(is_time_expired(instance)) {
        tsp_log(TSP_LOG_RESULTS, "Time for computation expired!\n\tStopping time: [%lf]\n\tExplored nodes: [%d]\n",(double)time(NULL)-instance->start_time_sec,0); 
        return;
    }
    
    do{
        int idx_a, idx_b;

        if(is_time_expired(instance)) {
            tsp_log(TSP_LOG_RESULTS, "Time for computation expired!\n\tStopping time: [%lf]",(double)time(NULL)-instance->start_time_sec); 
            return;
        }

        _find_best_2opt_move(instance,solution, &idx_a, &idx_b, &delta, NULL, epoch, 0);

        if(delta < -EPSILON){

            _apply_2opt_move(instance, solution, idx_a, idx_b, delta);

            //tsp_log(TSP_LOG_RESULTS, "[2OPT] Move:(%4d, %4d)->(%4d, %4d), Cost Improvment: %10.4lf, Total Cost: %10.4lf, Time: %lf\n", 
           //         solution->tour[idx_a], solution->tour[(idx_a+1)%n],
             //       solution->tour[idx_b], solution->tour[(idx_b+1)%n],
               //     delta, solution->cost, (double)time(NULL)-instance->start_time_sec);
            add_cost_point(instance, solution->cost, instance->optimal_solution.cost);
        }

        tsp_die(TSP_DEBUG_BASIC, check_tour(instance, solution), "2-OPT MOVE has invalidated the solution!");

        _update_incumbent(instance, solution); 

        /*if(epoch%10 == 0){
            plot_tsp_solution(instance, solution); 
        } */
        epoch++;


    }while (delta < -EPSILON); //instead of iterating until the delta is negative for numerical stability   

    //plot_tsp_solution(instance, solution); //plot the final solution after no improving move is found

    tsp_log(TSP_LOG_RESULTS, "No improving 2-opt move found! Local optimum reached.\n");
}

// Use a zig-zag pattern to update the tenure for a specific iteration.
// The tenure will oscillate between min_tenure and max_tenure.
void _update_tenure(int* tenure, int epoch, int min_tenure, int max_tenure, double slope) {
    // Safety check: ensure valid parameters
    if (max_tenure <= min_tenure || slope <= 0) {
        *tenure = min_tenure;
        return;
    }

    // The effective range the tenure can fluctuate
    int amplitude = max_tenure - min_tenure;
    
    // A full cycle (up to max and back down to min) is double the amplitude
    int cycle_length = 2 * amplitude;
    
    // Calculate the current position in the cycle based on epoch and slope
    int current_pos = (int)((epoch * slope)) % cycle_length;
    
    // Zig (increasing): first half of the cycle
    if (current_pos <= amplitude) {
        *tenure = min_tenure + current_pos;
    } 
    // Zag (decreasing): second half of the cycle
    else {
        // Equivalent to: max_tenure - (current_pos - amplitude)
        *tenure = min_tenure + (cycle_length - current_pos); 
    }

    tsp_die(TSP_DEBUG_BASIC, *tenure < min_tenure || *tenure > max_tenure, "Calculated tenure is out of bounds in _update_tenure\n");
}



void taboo_search(tsp_instance_t* instance, tsp_solution_t* solution,int min_taboo_tenure, int max_taboo_tenure, double slope) {
    tsp_die(TSP_DEBUG_BASIC, !instance || !instance->points || !solution || !solution->tour, "Invalid input to taboo_search\n");
    tsp_log(TSP_LOG_INFO, "Starting 2-opt Taboo Search...\n");

    tsp_die(TSP_DEBUG_BASIC, !instance || !instance->points || !solution || !solution->tour, "Invalid input to refining_heuristic_2opt\n");
    tsp_die(TSP_DEBUG_CAREFULL, check_tour(instance,solution), "Solution passed is not valid");
   
    double  delta   = PLUS_INF;
    int     epoch = 0; // used to limit the number of plots 1/10 will be submitted
    int     n       = solution->n_vertex;
    int     current_tenure     = 0;

    init_cost_plot(instance);

    if(is_time_expired(instance)) {
        tsp_log(TSP_LOG_RESULTS, "Time for computation expired!\n\tStopping time: [%lf]\n\tExplored nodes: [%d]\n",(double)time(NULL)-instance->start_time_sec,0); 
        close_cost_plot(instance);
        return;
    }

    int * taboo_list = (int*)safe_malloc(instance->n_vertex * sizeof(int));
    for(int i=0; i<instance->n_vertex; i++){ taboo_list[i] = -0x7fffff; }
    
    do{
        int idx_a, idx_b;

        if(is_time_expired(instance)) {
            tsp_log(TSP_LOG_RESULTS, "Time for computation expired!\n\tStopping time: [%lf]",(double)time(NULL)-instance->start_time_sec); 
            break;
        }

        _update_tenure(&current_tenure, epoch, min_taboo_tenure, max_taboo_tenure, slope);


        _find_best_2opt_move(instance,solution, &idx_a, &idx_b, &delta, taboo_list, epoch, current_tenure);

        if(idx_a == -1){
            tsp_log(TSP_LOG_INFO, "No non-taboo move found! Stopping taboo search.\n");
            break;
        }

        _apply_2opt_move(instance, solution, idx_a, idx_b, delta);


        int is_new_incumbent = _update_incumbent(instance, solution); 
        
        add_cost_point(instance, solution->cost, instance->optimal_solution.cost);
        

        tsp_die(TSP_DEBUG_BASIC, check_tour(instance, solution), "2-OPT MOVE has invalidated the solution!");

        if(is_new_incumbent){
            plot_tsp_solution(instance, solution); 
        } 

        tsp_log(TSP_LOG_RESULTS, "[2OPT] Move:(%4d, %4d)->(%4d, %4d), Cost Improvment: %10.4lf, Total Cost: %10.4lf, Tenure: %d, Best Cost: %10.4lf %c, Time: %lf\n", 
        solution->tour[idx_a], solution->tour[(idx_a+1)%n],
        solution->tour[idx_b], solution->tour[(idx_b+1)%n],
        delta, solution->cost, current_tenure, instance->optimal_solution.cost,(is_new_incumbent ? '*' : ' '), (double)time(NULL)-instance->start_time_sec);

        epoch++;


    }while (1); //instead of iterating until the delta is negative for numerical stability   

    plot_tsp_solution(instance, solution); //plot the final solution after no improving move is found
    close_cost_plot(instance);
    free(taboo_list);

    tsp_log(TSP_LOG_RESULTS, "No improving 2-opt move found! Local optimum reached.\n");

}



//we have a vector of indices of nodes, sort them by distance from the last node 
void _insertion_sort(tsp_instance_t* instance, tsp_solution_t* solution, int node_idx, int *best_nodes, int size, int candidate_idx){

    int current_city = solution->tour[node_idx];
    int candidate_city = solution->tour[candidate_idx];

    // Check if the candidate is worse than the worst node currently in the top-k
    if(best_nodes[size-1] != -1) {
        int worst_city = solution->tour[best_nodes[size-1]];
        if(dist(current_city, candidate_city, instance) >= dist(current_city, worst_city, instance)){
            return; // candidate is worse than the worst node
        }
    }

    best_nodes[size-1] = candidate_idx;
    
    for(int i = size-1; i > 0; i--){
        if(best_nodes[i-1] == -1){
            _swap_array_pos(best_nodes, i, i-1); // Bubble up past empty slots
        }
        else {
            int city_a = solution->tour[best_nodes[i]];
            int city_b = solution->tour[best_nodes[i-1]];
            
            // Compare TRUE distances!
            if(dist(current_city, city_a, instance) < dist(current_city, city_b, instance)){
                _swap_array_pos(best_nodes, i, i-1);
            }
            else{
                break;
            }
        }
    }
}

//greedy construction of nearest neighbor
void _grasp_nearest_neighbor_heuristic(tsp_instance_t* instance, tsp_solution_t* solution, int starting_node, int k){

    tsp_die(TSP_DEBUG_BASIC,    !instance || !solution || !instance->points || solution->tour,  "Invalid input to _nearest_neighbor_heuristic\n");
    tsp_die(TSP_DEBUG_BASIC,    starting_node < 0 || starting_node >= instance->n_vertex,       "Invalid starting node index for _nearest_neighbor_heuristic\n");
    tsp_die(TSP_DEBUG_BASIC,    k>instance->n_vertex || k<1,                                    "Invalid parameter k in _nearest_neighbour_heurisitc\n");
 

    solution->n_vertex = instance->n_vertex;
    solution->tour = (int*)safe_malloc(instance->n_vertex * sizeof(int));
    solution->cost = 0.0;

    int * best_k = (int*) safe_malloc(sizeof(int) * k);
    
    tsp_die(TSP_DEBUG_BASIC, !solution->tour, "Memory allocation for shuffled_starting_nodes failed!\n");
    
    for(int j=0; j<instance->n_vertex; j++){
        solution->tour[j]=j;
    }

    _swap_array_pos(solution->tour, 0, starting_node);
    

    for(int i=0; i<instance->n_vertex-1;i++){
        
        memset(best_k, -1, sizeof(int) * k);
        double minimum_distance = PLUS_INF;
        int minimum_index = -1;

        for(int j=i+1; j<instance->n_vertex;j++){
            _insertion_sort(instance,solution, i, best_k, k, j);
        }
        if(rand()%100<20){ //random 20 % chance of choosing a random node in the top k nearest
            int remaining_nodes = instance->n_vertex - (i+1);
            minimum_index = best_k [rand()% (remaining_nodes<k ? remaining_nodes : k)];
            minimum_distance = dist(solution->tour[i],solution->tour[minimum_index],instance);
        }
        else{
            minimum_index = best_k [0]; //nearest node
            minimum_distance = dist(solution->tour[i],solution->tour[minimum_index],instance);
        }
        tsp_die(TSP_DEBUG_BASIC, minimum_index==-1,"Minimum vertex wasn't found\n");
        
        solution->cost+=minimum_distance;
        _swap_array_pos(solution->tour, i+1, minimum_index);
    }

    solution->cost+=dist(solution->tour[solution->n_vertex-1], solution->tour[0], instance);
    free(best_k);
}

//shuffles a an array long n
void _shuffle(int *array, int n) {
    if (n > 1) {
        for (int i = 0; i < n - 1; i++) {
        
            int j    =  i + rand() / (RAND_MAX / (n - i) + 1);

            tsp_die(TSP_DEBUG_BASIC, (j>n-1 || j<i), "Invalid index generated\n");
            
            int tmp  =  array[j];
            array[j] =  array[i];
            array[i] =  tmp;
        }
    }
}

//initilizes an array and shuffles it (random permutation)
void _make_random_permutation(int * array, int n){
    for(int i=0; i<n; i++){array[i]=i;}
    _shuffle(array,n);
}

//log the starting nodes at each iteration 
//greedy construction of nearest neighbor
void grasp_nearest_neighbor_heuristic(tsp_instance_t* instance, tsp_solution_t* solution, int k){
    tsp_log(TSP_LOG_INFO,           "Starting Nearest Neighbor Heuristic...\n");

    tsp_die(TSP_DEBUG_BASIC,    !instance || !instance->points, "Invalid input to compute NN Heuristic\n");
    
    if(is_time_expired(instance)) {
        tsp_log(TSP_LOG_RESULTS,    "Time for computation expired!\n\tStopping time: [%lf]\n\tExplored nodes: [%d]\n",(double)time(NULL)-instance->start_time_sec,0); 
        return;
    }
    
    int* shuffled_starting_nodes = (int*)safe_malloc(instance->n_vertex * sizeof(int));
    tsp_die(TSP_DEBUG_BASIC,    !shuffled_starting_nodes, "Memory allocation for shuffled_starting_nodes failed!\n");


    //use rand 01
    _make_random_permutation(shuffled_starting_nodes, instance->n_vertex);
 
    for(int i=0;i<instance->n_vertex;i++){

        tsp_solution_t current_solution;
        init_solution(&current_solution); 
        
        _grasp_nearest_neighbor_heuristic(instance, &current_solution, shuffled_starting_nodes[i],k);
        check_tour(instance, &current_solution);

        tsp_log(TSP_LOG_RESULTS, "[NN] Starting node: %4d, Cost: %11.4lf, Incumbment: %11.4lf %c, Time: %6.1lf\n", 
            shuffled_starting_nodes[i] ,
            current_solution.cost, 
            solution->cost, 
            (current_solution.cost <solution->cost -EPSILON ? '*':' '), 
            (double)time(NULL)-instance->start_time_sec);
        
        int update_done = 0;
        if(current_solution.cost<solution->cost){
            copy_solution(solution, &current_solution);
            update_done = 1;
        }
        
        //convenient time to check if we need to stop the computation without causing memory leaks        
        if(is_time_expired(instance)) {
            tsp_log(TSP_LOG_RESULTS, "Time for computation expired!\n\tStopping time: [%lf]\n\tExplored nodes: [%d]\n",(double)time(NULL)-instance->start_time_sec,i);
            free_tsp_solution(&current_solution);
            break;
        } 

        if(update_done) plot_tsp_solution(instance, solution);

        free_tsp_solution(&current_solution);
    }

    free(shuffled_starting_nodes);

    tsp_die(TSP_DEBUG_CAREFULL,!solution->tour,"No solution found!\n");
    tsp_log(TSP_LOG_INFO, "Nearest Neighbor Heuristic completed!\n");
}

void nearest_neighbor_heuristic(tsp_instance_t* instance, tsp_solution_t* solution){ //bootstrap
    grasp_nearest_neighbor_heuristic(instance, solution, 1);
}


//START GEMINI-SLOP

// 1. Cross product using your vertex_t struct
// Returns > 0 if O-A-B make a left turn (counter-clockwise)
// Returns < 0 if they make a right turn (clockwise)
// Returns 0 if they are collinear
double _cross_product(vertex_t O, vertex_t A, vertex_t B) {
    return (A.x - O.x) * (B.y - O.y) - (A.y - O.y) * (B.x - O.x);
}

// 2. Helper struct: used to keep track of the original node ID during qsort
typedef struct {
    int id;
    vertex_t v;
} hull_point_t;

// Comparator for qsort (sorts by X, then by Y)
int _cmp_points(const void* a, const void* b) {
    hull_point_t* p1 = (hull_point_t*)a;
    hull_point_t* p2 = (hull_point_t*)b;
    
    if (p1->v.x < p2->v.x) return -1;
    if (p1->v.x > p2->v.x) return 1;
    if (p1->v.y < p2->v.y) return -1;
    if (p1->v.y > p2->v.y) return 1;
    return 0;
}

// 3. MAIN FUNCTION
// Computes the Convex Hull and returns 'm' (number of vertices in the hull)
int _convex_hull(tsp_instance_t* instance, tsp_solution_t* solution) {
    int n = instance->n_vertex;
    solution->n_vertex = n;
    
    // Allocazione del tour a permutazione
    solution->tour = (int*)safe_malloc(n * sizeof(int));
    tsp_die(TSP_DEBUG_BASIC, !solution->tour, "Memory allocation failed for solution tour\n");
    solution->cost = 0;

    // A. INITIALIZATION
    // Mettiamo tutto a -1 per indicare le posizioni vuote della permutazione
    for (int i = 0; i < n; i++) {
        solution->tour[i] = -1;
    }

    if (n < 3) return 0; // Return m=0 se non ci sono abbastanza punti

    // B. COPY POINTS FOR SORTING
    hull_point_t* pts = (hull_point_t*)safe_malloc(n * sizeof(hull_point_t));
    for (int i = 0; i < n; i++) {
        pts[i].id = i;
        pts[i].v.x = instance->points[i].x; 
        pts[i].v.y = instance->points[i].y;
    }

    // C. SORTING (O(n log n))
    qsort(pts, n, sizeof(hull_point_t), _cmp_points);

    // D. MONOTONE CHAIN ALGORITHM
    int* hull = (int*)safe_malloc(2 * n * sizeof(int));
    int k = 0;

    // Build Lower Hull
    for (int i = 0; i < n; i++) {
        while (k >= 2 && _cross_product(pts[hull[k-2]].v, pts[hull[k-1]].v, pts[i].v) <= 0) {
            k--;
        }
        hull[k++] = i;
    }

    // Build Upper Hull
    for (int i = n - 2, t = k + 1; i >= 0; i--) {
        while (k >= t && _cross_product(pts[hull[k-2]].v, pts[hull[k-1]].v, pts[i].v) <= 0) {
            k--;
        }
        hull[k++] = i;
    }

    k--; // Remove duplicate (the last node coincides with the first)

    // E. CYCLE CREATION AND COST CALCULATION
    int m = k; // k is exactly the number 'm' of vertices in the Convex Hull
    
    for (int i = 0; i < m; i++) {
        int current_node = pts[hull[i]].id;
        int next_node = pts[hull[(i + 1) % m]].id;
        
        // Inseriamo il nodo sequenzialmente nel nostro array di permutazione
        solution->tour[i] = current_node;
        
        // Il costo si calcola sempre tra il nodo corrente e quello successivo nel ciclo chiuso
        solution->cost += dist(current_node, next_node, instance); 
    }

    // F. CLEANUP AND RETURN
    free(pts);
    free(hull);
    
    // Ritorniamo il numero di vertici inseriti!
    return m;
}

//END GEMINI-SLOP

int _longest_edge(tsp_instance_t* instance, tsp_solution_t* solution){
    tsp_die(TSP_DEBUG_BASIC, !instance || !instance->points || !solution, "Invalid input to __int_longest_edge\n");
    tsp_die(TSP_DEBUG_BASIC,instance->n_vertex<2,"No cycle is possible!\n");

    int n = instance->n_vertex;
    solution->n_vertex = n;
    solution->tour = (int*)safe_malloc(n * sizeof(int));
    solution->cost=0;

    double max_distance= 0;
    int a =-1, b=-1; //3-cycle vertexes

    for(int i =0; i<n; i++){
        for(int j =0; j<n; j++){
            if(i!=j && dist(i,j,instance) > max_distance){
                max_distance = dist(i,j,instance);
                a=i;
                b=j;
            }
        }
    }

    solution->cost=2*max_distance;

    tsp_die(TSP_DEBUG_PEDANTIC, a==-1 || b==-1, "No longest edge found!\n");

    for(int i=0; i<n; i++){
        solution->tour[i]=-1;
    }  
    solution->tour[0]=a;
    solution->tour[1]=b;

    return 2;
}

typedef struct {
    //partion of nodes inserted in the cycle [0,curr_m] are nodes in the cycle the others aren't
    int* partition;
    //best_insertion_node[i] holds at the iteration j the best position in the partial cycle to insert the node i
    int* best_insertion_node;
    //for each best_inserition[i], best_extra_mileage[i] hold the cost of inserting node i after best_insertion_node[i]
    double* best_extra_mileage;
    //current size of the partial cycle
    int curr_m;
} tsp_em_cache_t;

double _compute_delta_em_(tsp_instance_t* instance, int a , int b, int c){
    return    dist(a, c, instance) 
            + dist(c, b, instance) 
            - dist(a, b, instance) ;             
}

void _compute_best_inserting_arc(tsp_instance_t* instance, tsp_solution_t* solution, int node_to_insert, tsp_em_cache_t* cache) {
    
    double min_val = PLUS_INF;
    int best_node = -1;
    
    for (int j = 0; j < cache->curr_m; j++) {
        // Il nodo corrente nel ciclo parziale
        int iter_node = solution->tour[j]; 
        
        // Il nodo successivo (con wrap-around all'inizio se siamo all'ultimo elemento)
        int next_node = solution->tour[(j + 1) % cache->curr_m]; 
        
        double val = _compute_delta_em_(instance, iter_node, next_node, node_to_insert);
                     
        if (val < min_val) {
            min_val = val;
            best_node = iter_node;
        }
    }
    
    cache->best_extra_mileage[node_to_insert] = min_val;
    cache->best_insertion_node[node_to_insert] = best_node;
}

int _find_array_index(int * array, int n ,int target){
    tsp_die(TSP_DEBUG_BASIC, !array || n<0, "Invalid arguments for sequential search method \n");
    
    for(int i= 0; i<n; i++){
        if(array[i]==target){
            return i;
        }
    }

    return -1;
}

void _init_cache(tsp_instance_t* instance, tsp_solution_t* solution, tsp_em_cache_t* cache, int initial_m){
    int n =solution->n_vertex;
    cache->partition = (int*)safe_malloc(n * sizeof(int));
    cache->best_insertion_node = (int*)safe_malloc(n * sizeof(int));
    cache->best_extra_mileage = (double*)safe_malloc(n*sizeof(double));

    //We create a partition of nodes [A,B], A contains the m cycle nodes given by the convex_hull heuristic, while B contains all the other nodes

    for(int i=0; i<n;i++){ //init partition with standard cycle
        cache->partition[i]=i;
    }

    for(int i =0; i<initial_m;i++){
        int relative_pos = _find_array_index(&cache->partition[i], n - i, solution->tour[i]); 
        tsp_die(TSP_DEBUG_BASIC, relative_pos == -1, "Initial cycle node not found in partition!\n");
        
        int absolute_pos = i + relative_pos; 
        _swap_array_pos(cache->partition, i, absolute_pos);
    }

    cache->curr_m=initial_m;

    //Initialize the data structures after the m cycle is given
    //already inserted nodes (m-cycle) have non invalid values in the ds
    for(int i=0; i<cache->curr_m;i++){
        int curr_node = cache->partition[i];
        cache->best_insertion_node[curr_node]=-1;
        cache->best_extra_mileage[curr_node]=PLUS_INF;
    }

    for(int i=cache->curr_m; i<n;i++){
        int curr_node = cache->partition[i]; //current node to evaluate (in the set of nodes outside the cycle)
        _compute_best_inserting_arc(instance, solution, curr_node, cache);
    }
}

void _insert_node_in_cycle(tsp_solution_t* solution, int insertion_node, int entering_node, double extra_mileage, int curr_m) {
    
    int ins_idx = -1;
    
    // Find the index after which we have to insert the node
    for(int i = 0; i < curr_m; i++) {
        if(solution->tour[i] == insertion_node) {
            ins_idx = i;
            break;
        }
    }
    
    tsp_die(TSP_DEBUG_BASIC, ins_idx == -1, "Insertion node not found in the partial tour!\n");

    // Shift the elements to make space for insertion
    int elements_to_move = curr_m - (ins_idx + 1);
    if (elements_to_move > 0) {
        memmove(&solution->tour[ins_idx + 2], 
                &solution->tour[ins_idx + 1], 
                elements_to_move * sizeof(int));
    }

    // insert entering node in the cycle
    solution->tour[ins_idx + 1] = entering_node;
    solution->cost += extra_mileage;
}

void _update_cache(tsp_instance_t* instance, tsp_solution_t* solution, int insertion_node, int entering_node, int old_successor, tsp_em_cache_t* cache){
    int n = instance->n_vertex;
    
    //for each node outside the partition there are 2 new position to be inserted between insertion_node and entering_node, between entering_node and old_successor
    //if one of the two has lower cost than the old best you need to update the ds
    for(int j=cache->curr_m; j<n;j++){
        int curr_node = cache->partition[j]; 
        if(cache->best_insertion_node[curr_node] == insertion_node) {
            _compute_best_inserting_arc(instance, solution, curr_node, cache);
        }
        else{
            double extra_mileage = _compute_delta_em_(instance, insertion_node, entering_node, curr_node);

            if(extra_mileage<cache->best_extra_mileage[curr_node]){
                cache->best_extra_mileage[curr_node]=extra_mileage;
                cache->best_insertion_node[curr_node]=insertion_node;
            }

            extra_mileage = _compute_delta_em_(instance, entering_node, old_successor ,curr_node);
            
            if(extra_mileage<cache->best_extra_mileage[curr_node]){
                cache->best_extra_mileage[curr_node]=extra_mileage;
                cache->best_insertion_node[curr_node]=entering_node;
            }
        }
        
    }
}

void _free_cache(tsp_em_cache_t* cache){
    free(cache->best_insertion_node);
    free(cache->best_extra_mileage);
    free(cache->partition);
}

typedef struct {
    int insertion_node;
    int entering_node;
    int best_j;              // index of the partion for the swap
    double extra_mileage;    // cost of the best step
} tsp_em_step_t;

void _compute_next_step(tsp_instance_t* instance, tsp_em_step_t* vars, tsp_em_cache_t* cache){
    vars->insertion_node=-1;
    vars->entering_node=-1;
    vars->best_j = -1; //keep track of the swap position for the partition
    vars->extra_mileage=PLUS_INF;

    int n = instance->n_vertex;

    //find best extra mileage
    for(int j=cache->curr_m;j<n;j++){
        if(vars->extra_mileage>cache->best_extra_mileage[cache->partition[j]]){
            vars->extra_mileage = cache->best_extra_mileage[cache->partition[j]];
            vars->insertion_node = cache->best_insertion_node[cache->partition[j]];
            vars->entering_node = cache->partition[j];
            vars->best_j=j;
        }
    }

    tsp_die(TSP_DEBUG_BASIC, vars->insertion_node==-1 || vars->entering_node==-1 || vars->best_j==-1 || vars->extra_mileage==PLUS_INF,"No insertion node!\n");
}

//greedy construction of the extra mileage heuristic using permutation representation
void extra_mileage_heuristic(tsp_instance_t* instance, tsp_solution_t* solution ,enum tsp_extra_mileage_init_type_t init_type){
    
    if(is_time_expired(instance)){
        tsp_log(TSP_LOG_WARNING, "Time has Expired skipping Extra Mileage Heuristic\n");
        return;
    }
    tsp_log(TSP_LOG_INFO, "Starting Extra Mileage Heuristic...\n");
    tsp_die(TSP_DEBUG_BASIC, !instance|| !instance->points || !solution, "Invalid arguments for extra mileage: null instance or uninitialized points\n");
    

    int m = -1;

    switch(init_type){
        case TSP_CONVEX_HULL:
            init_solution(solution);
            m = _convex_hull(instance, solution); 
            break;
        case TSP_LONGEST_EDGE:
            init_solution(solution);
            m = _longest_edge(instance, solution);
            break;
        case TSP_GENETIC_ALG:
            //don't init the solution if we're in the genetic alg case
            m=0;
            for(int i = 0; i < instance->n_vertex; i++){
                if(solution->tour[i] == -1){
                    break;
                }
                m++;
            }
            break;
        default:
            tsp_die(TSP_DEBUG_BASIC,1,"INVALID INIT TYPE\n");
    } 

    tsp_die(TSP_DEBUG_CAREFULL, m==-1, "Initialization of the m-cycle has returned an invalid value\n");

    plot_tsp_solution(instance, solution);

    tsp_die(TSP_DEBUG_BASIC, fabs(compute_cost_partial_tour(instance, solution, m)-solution->cost)>EPSILON,"INCOMPATIBLE COST VALUES: %f, %f \n",compute_cost_partial_tour(instance, solution, m),solution->cost );

    int n = instance->n_vertex;
    int counter = 0; // used to limit the number of plots 1/10 will be submitted

    tsp_em_cache_t cache;
    _init_cache(instance, solution, &cache, m);

    // Insert nodes outside of the m-cycle
    for(int i = cache.curr_m; i < n; i++){
        tsp_em_step_t vars;
        _compute_next_step(instance, &vars, &cache);
        
        // 2. Troviamo il vecchio successore scorrendo la permutazione
        int old_successor = -1;
        for(int k = 0; k < cache.curr_m; k++) {
            if(solution->tour[k] == vars.insertion_node) {
                // Trovato! Il successore è l'elemento successivo (con wrap-around)
                old_successor = solution->tour[(k + 1) % cache.curr_m];
                break;
            }
        }
        tsp_die(TSP_DEBUG_BASIC, old_successor == -1, "Insertion node not found in partial tour!\n");
        
        // 3. Inserimento nel ciclo passando curr_m
        _insert_node_in_cycle(solution, vars.insertion_node, vars.entering_node, vars.extra_mileage, cache.curr_m);

        tsp_die(TSP_DEBUG_BASIC, fabs(compute_cost_partial_tour(instance, solution, cache.curr_m+1)-solution->cost)>EPSILON,"INCOMPATIBLE COST VALUES: %f, %f \n",compute_cost_partial_tour(instance, solution, cache.curr_m+1),solution->cost );

        cache.best_insertion_node[vars.entering_node]=-1;
        cache.best_extra_mileage[vars.entering_node]=PLUS_INF;

        // swap in the partition and update curr_m
        _swap_array_pos(cache.partition, vars.best_j, cache.curr_m);
        cache.curr_m++;

        // update cache using the old_successor found before the memmove
        _update_cache(instance, solution, vars.insertion_node, vars.entering_node, old_successor, &cache);
        
        if(counter % 5 == 0) {
            plot_tsp_solution(instance, solution);
        }
        counter++;
    }

    int update_done = _update_incumbent(instance,solution);
    if(update_done) plot_tsp_optimal_solution(instance);    

    tsp_log(TSP_LOG_RESULTS, "Extra Mileage Heuristic completed! Elapsed time for the computation: %lf\n", (double)time(NULL)-instance->start_time_sec);

    _free_cache(&cache);
}

void _simple_sort(int* array, int n){
    for(int i=0; i<n-1; i++){
        for(int j=0; j<n-i-1; j++){
            if(array[j]>array[j+1]){
                _swap_array_pos(array, j, j+1);
            }
        }
    }
}
void _apply_kick_3opt(tsp_instance_t* instance, tsp_solution_t* solution){
    tsp_die(TSP_DEBUG_BASIC, !instance || !instance->points || !solution || !solution->tour, "Invalid input to __apply_kick_3opt\n");
    tsp_die(TSP_DEBUG_BASIC, solution->n_vertex<6, "Not enough nodes for 3-opt kick\n");

    int n = solution->n_vertex;

    int idxs[3];
    do{
        idxs[0] = rand() % n;
        idxs[1] = rand() % n;
        idxs[2] = rand() % n;
        // Ensure all indices are distinct
    } while (idxs[0] == idxs[1] || idxs[0] == idxs[2] || idxs[1] == idxs[2]);

    _simple_sort(idxs, 3); // Sort the indices to ensure idxs[0] < idxs[1] < idxs[2]

    tsp_log(TSP_LOG_RESULTS, "Applied 3-opt kick on indices(NODE) [%4d (%4d), %4d (%4d), %4d (%4d)]\n", idxs[0], solution->tour[idxs[0]], idxs[1], solution->tour[idxs[1]], idxs[2], solution->tour[idxs[2]]);


    int size_seg2 = idxs[1] - idxs[0];
    int size_seg3 = idxs[2] - idxs[1];
   
    int * tmp_buffer = (int*)safe_malloc((size_seg2 + size_seg3) * sizeof(int));
    
    for(int i=0; i<size_seg3; i++){
        tmp_buffer[i] = solution->tour[idxs[1]+1+i];
    }

    for(int i=0; i<size_seg2; i++){
        tmp_buffer[size_seg3+i] = solution->tour[idxs[0]+1+i];
    }

    for (int i = 0; i < size_seg2 + size_seg3; i++) {
        solution->tour[idxs[0] + 1 + i] = tmp_buffer[i];
    }
    
    solution->cost = compute_cost_tour(instance, solution);

    free(tmp_buffer);
}

void vns(tsp_instance_t* instance, tsp_solution_t* solution, int max_no_improv, int max_no_improv_perturb, int k_max){
    tsp_log(TSP_LOG_INFO, "Starting Variable Neighborhood Search...\n");
    tsp_die(TSP_DEBUG_BASIC, !instance || !instance->points || !solution || !solution->tour, "Invalid input to vns\n");
    tsp_die(TSP_DEBUG_CAREFULL, check_tour(instance, solution), "Initial solution is not valid in vns\n");

    int no_improv = 0;
    int no_improv_perturb = 0;
    int k = 1;


    // Initialize the new plot
    init_cost_plot(instance);

    while(!is_time_expired(instance) && no_improv < max_no_improv){
        tsp_solution_t candidate;
        init_solution(&candidate);  
        copy_solution(&candidate, solution);

        for(int i=0; i<k; i++){
            _apply_kick_3opt(instance, &candidate);
        }

        add_cost_point(instance, candidate.cost, instance->optimal_solution.cost);
   

        // Apply local search (2-opt)
        refining_heuristic_2opt(instance, &candidate);

        int update_done = _update_incumbent(instance, &candidate);

        // Plot the cost of the candidate evaluated in this loop, and the current optimal
        add_cost_point(instance, candidate.cost, instance->optimal_solution.cost);


        if(update_done){
            no_improv = 0;
            no_improv_perturb = 0;
            plot_tsp_optimal_solution(instance);
            tsp_log(TSP_LOG_RESULTS, "New incumbent found with cost: %lf\n", instance->optimal_solution.cost);
        } else {
            no_improv++;
            no_improv_perturb++;
        }

        if(no_improv_perturb >= max_no_improv_perturb){
            k = (k % k_max) + 1; // Incrementa k e resetta se supera k_max
            no_improv_perturb = 0;
        }

        free_tsp_solution(&candidate);
    }
    
    plot_tsp_optimal_solution(instance);
    tsp_log(TSP_LOG_RESULTS, "Va    riable Neighborhood Search completed! Elapsed time for the computation: %lf\n", (double)time(NULL)-instance->start_time_sec);
    
    // Close the cost plot at the end (or leave it open if you pass TSP_PLOT_INTERACTIVE logic)
    close_cost_plot(instance); 
}

void _randomize_tour(tsp_instance_t* instance, tsp_solution_t * solution){
    tsp_die(TSP_DEBUG_BASIC, instance->n_vertex!=solution->n_vertex || !instance->points || !solution->tour, "Invalid arguments for _randomize_tour!\n");

    _make_random_permutation(solution->tour, solution->n_vertex);

    solution->cost = compute_cost_tour(instance, solution);
}

tsp_solution_t* _generate_population(tsp_instance_t* instance, tsp_solution_t* champion, int population_size, int n_kicks){
    tsp_log(TSP_LOG_WARNING, "[GEN_ALG] Generating population \n");
    tsp_die(TSP_DEBUG_BASIC,!champion || !champion->tour || population_size<=0, "Invalid arguments to _generate_population function\n");

    tsp_solution_t* population = (tsp_solution_t*)safe_malloc(population_size * sizeof(tsp_solution_t));
    clock_t start_time;
    for(int i =0 ; i < population_size; i++){
        if(i==0 || i == 50)
            start_time = clock();
    
        init_solution(&population[i]);
        copy_solution(&population[i], champion);

        if(i>0){ //keep the original champion
            //apply a few 3opt kicks to get a different random individual
            if (i < population_size / 2) {
                // Half the population are mutated elite clones
                for(int j = 0; j<n_kicks; j++) 
                    _apply_kick_3opt(instance, &population[i]);
            } 
            else {
                // Half the population is PURE CHAOS (Random tours + 2opt)
                // Assuming you have a function that randomizes the tour array
                _randomize_tour(instance, &population[i]); 
            }
            
            refining_heuristic_2opt(instance, &population[i]); //refine it with 2-opt to get a higher fitness individual
        }

        check_tour(instance,&population[i] );

        if(i==0){
            double elapsed_ms = ((double)(clock() - start_time) / CLOCKS_PER_SEC) * 1000.0;
            printf("GENERATING INSTANCE TIME FOR REFERENCE + 3 OPT KICK: %.3lf ms \n", elapsed_ms);
        }
            
        if(i==50){
            double elapsed_ms = ((double)(clock() - start_time) / CLOCKS_PER_SEC) * 1000.0;
            printf("GENERATING INSTANCE TIME FOR RANDOM INSTANCE + 2 OPT: %.3lf ms \n", elapsed_ms);
        }
            
    }

    return population;  
}

int _update_champion(tsp_solution_t * population, tsp_solution_t * champion, int* population_size){
    int champion_idx = 0;
    int has_champion_changed = 0;
    for(int i=0; i<*population_size; i++){
        if(population[i].cost<champion->cost){
            has_champion_changed = 1;
            copy_solution(champion, &population[i]);
            champion_idx = i;
        }
    }

    //swap champion in position 0 (so that we don't kill it when updating the population)
    tsp_solution_t tmp = population[0];
    population[0] = population[champion_idx];
    population[champion_idx] = tmp;

    return has_champion_changed;
}

void _free_population(tsp_solution_t * population, int population_size){
    for(int i=0; i<population_size; i++){
        free_tsp_solution(&population[i]);
    }

    free(population);
}

void _update_population(tsp_instance_t * instance, tsp_solution_t * population, int* population_size){

    if(is_time_expired(instance)){
        tsp_log(TSP_LOG_WARNING, "[GEN_ALG] Time has expired skipped update population");
        return;
    }

    int original_size = *population_size;

    int * dead = (int*)safe_malloc((original_size)*sizeof(int));
    memset(dead, 0, original_size * sizeof(int));

    //KILL HALF THE POPULATION (AT RANDOM WITH INVERSE PROBABILILITY TO THE COST OF THE SOLUTION)
    for(int i=0; i<original_size/2;i++){
        double total_alive_cost = 0;

        for(int j = 1; j<original_size; j++){
            if(!dead[j]){
                total_alive_cost += population[j].cost;
            } 
        }

        double spin = ((double)rand() / RAND_MAX) * total_alive_cost; //spin the wheel and get a value in [0, total_alive_cost]
        double accumulated_cost = 0;
        
        for(int j=1; j<original_size; j++){
            if(!dead[j]){
                accumulated_cost += population[j].cost;
                if(accumulated_cost>= spin){
                    dead[j]=1;
                    (*population_size)--;
                    break;
                }
            }
        }
    }

    //PUSH THE BODIES TO THE BACK OF THE ARRAY
    int back = original_size-1;
    for(int i= original_size-1; i>=0; i--){
        if(dead[i]){
            tsp_solution_t tmp = population[i];
            population[i] = population[back];
            population[back]= tmp;
            back--;
        }
    }

    free(dead);

    //BREED SURVIVORS TO FILL THE POPULATIONS

    int * visited = (int*)safe_malloc(instance->n_vertex * sizeof(int));
    int size;
    for(int i = original_size/2; i < original_size; i++){
        if(is_time_expired(instance)){
            tsp_log(TSP_LOG_WARNING, "[GEN_ALG] Time has expired while breeding, new populations size : %i\n", *population_size);
            free(visited);
            return;
        }
        memset(visited, 0, instance->n_vertex * sizeof(int));
        size = 0;

        //pick the best instances between 10 random draws (get better parents)
        // TOURNAMENT SELECTION FOR PARENT A
        int t1 = rand() % (original_size/2);
        int t2 = rand() % (original_size/2);
        int t3 = rand() % (original_size/2);
        int a = t1;
        if (population[t2].cost < population[a].cost) a = t2;
        if (population[t3].cost < population[a].cost) a = t3;

        // TOURNAMENT SELECTION FOR PARENT B
        int b;
        do {
            t1 = rand() % (original_size/2);
            t2 = rand() % (original_size/2);
            t3 = rand() % (original_size/2);
            b = t1;
            if (population[t2].cost < population[b].cost) b = t2;
            if (population[t3].cost < population[b].cost) b = t3;
        } while (a == b);

        //cross over of soltions in position a, b of population

        int rotation = rand() % instance->n_vertex;
        population[i].cost=0;
        population[i].tour[0] = population[a].tour[rotation];
        visited[population[a].tour[rotation]] = 1;

        for(int j =1; j<population[i].n_vertex/2; j++){
            visited[population[a].tour[(j+rotation)%instance->n_vertex]] = 1;
            population[i].tour[j] = population[a].tour[(j+rotation)%instance->n_vertex];
            population[i].cost += dist(population[i].tour[j], population[i].tour[j-1], instance);
        }

        size=population[i].n_vertex/2;

        rotation = rand() % instance->n_vertex;

        for(int j = size; j<population[i].n_vertex; j++){
            if(visited[population[b].tour[(j+rotation)%instance->n_vertex]]){
                continue;
            }
            visited[population[b].tour[(j+rotation)%instance->n_vertex]] = 1;
            population[i].tour[size] = population[b].tour[(j+rotation)%instance->n_vertex];
            population[i].cost += dist(population[i].tour[size], population[i].tour[size-1], instance);
            size++;
        }

        population[i].cost += dist(population[i].tour[size-1], population[i].tour[0], instance); //close the tour
        
        for(int j = size; j<instance->n_vertex; j++){
            population[i].tour[j] = -1;
        }

        extra_mileage_heuristic(instance, &population[i], TSP_GENETIC_ALG); //adds the missing nodes to the tour by em policy
        if(!is_time_expired(instance)){
            //20 % chance of random mutation (5 kicks + 2 opt)
            if(rand()%100<20){
                for(int k  = 0 ; k< 5 ; k++)
                    _apply_kick_3opt(instance, &population[i]);
            }
            (*population_size)++; //after completing extra mileage (if the time didn't stop halfway the child is born)
            refining_heuristic_2opt(instance, &population[i]); //refine the new solution
        }
    }

    free(visited);
}

void _trigger_mass_extinction(tsp_instance_t * instance, tsp_solution_t * population, int population_size){
    int survivors = population_size * 0.05;
    if (survivors < 1) survivors = 1;

    for(int i = survivors; i < population_size; i++){ 
        _randomize_tour(instance, &population[i]); 
        refining_heuristic_2opt(instance, &population[i]);
    }
}

void genetic_algorithm(tsp_instance_t* instance, tsp_solution_t* champion, int population_size, int n_generations){
    double starting_time = (double)time(NULL);
    int n_better_solutions = 0;
    double original_cost = champion->cost;
    tsp_log(TSP_LOG_WARNING, "Starting Genetic Algorithm...\n");

    int original_size = population_size;

    tsp_die(TSP_DEBUG_BASIC, !instance || !instance->points || !champion || !champion->tour || champion->n_vertex!=instance->n_vertex, "Invalid input to genetic_algorithm heuristic\n");
    
    if(is_time_expired(instance)){
        tsp_log(TSP_LOG_RESULTS, "Time for computation expired!\n");
        return;
    }

    tsp_solution_t * population = _generate_population(instance, champion, population_size, 5);
    if(_update_champion(population, champion, &population_size)){ //new champion in population generation
        n_better_solutions++;
        plot_tsp_solution(instance, champion);
    }
    
    int stagnation_counter = 0;

    for(int i = 0 ; i < n_generations; i++){
        tsp_log(TSP_LOG_WARNING, "[GEN_ALG] Starting generation: %i\n", i);
        if(is_time_expired(instance)){
            tsp_log(TSP_LOG_WARNING, "[GEN_ALG] Time for computation expired! Computation time: %6.1lf, N. of Generations: %i , Best cost: %11.4lf\n", (double)time(NULL)-starting_time, i, champion->cost);
            break;
        }
              
        _update_population(instance, population, &population_size);
        
        double old_cost = champion->cost;
        //finds the highest fitness individual, saves it as the best solution in champion, and swaps it at the start of population (to avoid killing it)

        if(_update_champion(population, champion, &population_size)){
            tsp_log(TSP_LOG_WARNING, "[GEN_ALG] New champion found at generation: %i, cost: %11.4lf, cost difference: %11.4lf\n", i, champion->cost, champion->cost-old_cost);
            plot_tsp_solution(instance, champion);
            n_better_solutions++;
            stagnation_counter=0;
        }
        else{
            stagnation_counter++;
        }

        if(stagnation_counter>=(int)(0.1*n_generations)){
            tsp_log(TSP_LOG_WARNING, "[GEN_ALG] Oh no! Mass Extinction Event triggered at generation: %i!\n", i);
            _trigger_mass_extinction(instance, population, population_size);
            stagnation_counter = -(int)(0.1 * n_generations); //give it more time to recover
        }
    }

    _free_population(population, original_size);

    tsp_log(TSP_LOG_WARNING, "[GEN_ALG] Genetic Algorithm completed! Elapsed time for the computation: %6.1lf, Champions found: %i, Cost difference: %11.4lf\n", (double)time(NULL)-starting_time, n_better_solutions, champion->cost - original_cost);
}

void _reverse_succ_segment(int start, int end, int *succ, int n) {
    int *chain = (int *) safe_malloc(n * sizeof(int));
    tsp_die(TSP_DEBUG_BASIC, !chain, "Memory allocation failed in reverse_succ_segment!\n");

    int len = 0;
    int cur = start;
    while (1) {
        chain[len++] = cur;
        if (cur == end) break;
        cur = succ[cur];
    }

    for (int i = len - 1; i > 0; i--) {
        succ[chain[i]] = chain[i - 1];
    }

    free(chain);
}

void patching_heuristic(tsp_instance_t *inst, tsp_solution_t *solution, int *succ, int *comp, int ncomp) {
    tsp_die(TSP_DEBUG_BASIC, !inst || !solution || ncomp<1|| !succ || !comp , "Invalid argument in patching heuristic!\n");
    if(is_time_expired(inst)){
        tsp_log(TSP_LOG_INFO, "Timer Expired Skipping patching heuristic!\n");
        return;
    }
    tsp_log(TSP_LOG_INFO, "Starting patching heuristic...\n");


    while (ncomp > 1) {
        if(is_time_expired(inst)){
            tsp_log(TSP_LOG_RESULTS, "Patching Heuristic ended yielding the following results: timer expired!\n");
            return;
        }
        double best_delta = PLUS_INF;
        int best_a1 = -1, best_b1 = -1;
        int best_reverse = 0;

        for (int a1 = 0; a1 < inst->n_vertex; a1++) {
            int a2 = succ[a1];
            int comp_a = comp[a1];

            for (int b1 = 0; b1 < inst->n_vertex; b1++) {
                if (comp[b1] == comp_a) continue;
                int b2 = succ[b1];

                double removed = dist(a1, a2, inst) + dist(b1, b2, inst); //cost of removing 2 arcs a1->a2, b1->b2

                // Option 1 (no reversal): add (a1->b2) and (b1->a2)
                double delta1 = dist(a1, b2, inst) + dist(b1, a2, inst) - removed;

                // Option 2 (reversal of B): add (a1->b1) and (a2->b2)
                double delta2 = dist(a1, b1, inst) + dist(a2, b2, inst) - removed;

                if (delta1 < best_delta) { 
                    best_delta = delta1; 
                    best_a1 = a1; 
                    best_b1 = b1; 
                    best_reverse = 0; 
                }
                if (delta2 < best_delta) { 
                    best_delta = delta2; 
                    best_a1 = a1; 
                    best_b1 = b1; 
                    best_reverse = 1; //flag that you need to reverse the best current arc swap
                } 
            }
        }

        int best_a2 = succ[best_a1];
        int best_b2 = succ[best_b1];
        int comp_a  = comp[best_a1];
        int comp_b  = comp[best_b1];

        if (best_reverse) {
            _reverse_succ_segment(best_b2, best_b1, succ, inst->n_vertex);
            succ[best_a1] = best_b1;
            succ[best_b2] = best_a2;
        } else {
            succ[best_a1] = best_b2;
            succ[best_b1] = best_a2;
        }

        for (int i = 0; i < inst->n_vertex; i++) { //set comp of component b to component a
            if (comp[i] == comp_b) comp[i] = comp_a;
        }

        ncomp--;
    }

    // Rebuild solution from succ[]
    if (solution->tour) free(solution->tour);
    solution->tour    = (int *) safe_malloc(inst->n_vertex * sizeof(int));
    tsp_die(TSP_DEBUG_BASIC,!solution->tour, "Memory allocation failed in Patching heuristic!\n");
    solution->n_vertex = inst->n_vertex;

    double cost = 0.0;
    int idx = 0;
    solution->tour[0] = 0;
    for (int i = 1; i < inst->n_vertex; i++) {
        cost += dist(idx, succ[idx], inst);
        solution->tour[i] = succ[idx];
        idx = succ[idx];
    }
    cost += dist(idx, 0, inst);

    solution->cost = cost;

    tsp_log(TSP_LOG_RESULTS, "Patching Heuristic ended yielding the following results: tour found with cost: %11.5lf!\n", cost);
}

double _compute_average_delta_2opt(tsp_instance_t* instance, tsp_solution_t* solution, int n_moves){
    double sum = 0;
    for (int i = 0; i < n_moves; i++) {
        int idx1 = rand() % instance->n_vertex;
        int idx2 = rand() % instance->n_vertex;
        while (idx2 == idx1) {
            idx2 = rand() % instance->n_vertex;
        }
        sum += _compute_delta_2opt(instance, solution, idx1, idx2);
    }
    return sum / n_moves;
}

void simulated_annealing(tsp_instance_t* instance, tsp_solution_t* solution, int hotstart){
    tsp_die(TSP_DEBUG_BASIC, !instance || !instance->points || !solution || !solution->tour, "Invalid input to simulated annealing heuristic\n");
    tsp_die(TSP_DEBUG_CAREFULL, check_tour(instance, solution), "Initial solution is not valid in simulated annealing heuristic\n");

    tsp_log(TSP_LOG_INFO, "Starting Simulated Annealing...\n");
    //flag hotstart tells us if the solution passed is already a good solution 
    //it allows us to know how to set our initial temperature and cooling rate

    double initial_cost = solution->cost;
    double average_delta = _compute_average_delta_2opt(instance, solution, 100); //compute the average delta of 1000 random 2-opt moves
    int idx1, idx2;
    double delta, temp, cooling_rate;
    tsp_solution_t candidate;
    init_solution(&candidate);
    copy_solution(&candidate, solution);
    int epoch_length = instance->n_vertex * 10; // Number of moves per temperature level
    int current_epoch = 0;

    if(hotstart){
        temp = -average_delta / log(0.1); //set initial temperature to accept 10% of the worsening moves at the start
        cooling_rate = 0.99; //slow cooling for good initial solution (more exploitation)
    }
    else{
        temp = -average_delta / log(0.95); //set initial temperature to accept 95% of the worsening moves at the start (more exploration if we start with a bad solution)
        cooling_rate = 0.95; //faster cooling for bad initial solution (we get to intensification faster)
    }

    while(!is_time_expired(instance)){
        //get random 2-opt move
        idx1 = 0; idx2 = 0;
        while(idx2 == idx1){
            idx1 = rand() % instance->n_vertex;
            idx2 = rand() % instance->n_vertex;
        }
        if(idx1 > idx2){ //ensure idx1 < idx2 
            int tmp = idx1;
            idx1 = idx2;
            idx2 = tmp;
        }

        delta = _compute_delta_2opt(instance, &candidate, idx1, idx2);

        if(delta <0){
            _apply_2opt_move(instance, &candidate, idx1, idx2, delta);

            if(candidate.cost < solution->cost){
                copy_solution(solution, &candidate);
            }     
        }
        else{
            double random_val = (double)rand() / RAND_MAX;

            if(random_val <= exp(-delta / temp) ){
                _apply_2opt_move(instance, &candidate, idx1, idx2, delta);
            }

        }

        //update temperature
        current_epoch++;
        if (current_epoch >= epoch_length) {
            temp *= cooling_rate;
            current_epoch = 0; // Reset for the next temperature level
        }
    }

    free_tsp_solution(&candidate);
    tsp_log(TSP_LOG_RESULTS, "Simulated Annealing completed! Best solution found with cost: %11.5lf, cost improvement: %11.5lf\n", solution->cost, initial_cost -  solution->cost);
}