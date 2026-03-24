#include "tsp.h"



void load_tsp_instance(tsp_instance_t* instance, const char* problem_name) {

    //default values
    tsp_die(TSP_DEBUG_BASIC,(!instance),"Invalid parameters!\n");

    tsp_die(TSP_DEBUG_CAREFULL,instance->points || instance->n_vertex > 0,"Instance already contains points! Free the instance before loading a new one.\n");

    char    filepath[512] = {0};
    char    line[512]     = {0};
    FILE *  file          = NULL;

    //problem_name = basename(problem_name); // avoid path traversal
    int res = snprintf(filepath, sizeof(filepath), "%s%s%s", TSP_DATA_FOLDER, problem_name, TSP_INSTANCE_SUFFIX);

    tsp_die(TSP_DEBUG_BASIC,res < 0 || (long unsigned int)res >= sizeof(filepath),"Error: Problem name is too long or encoding error occurred.\n");


    file = fopen(filepath, "r");

    tsp_die(TSP_DEBUG_BASIC, !file, "Error: Unable to open file '%s'. Check if the file exists and is readable.\n", filepath);

    
    // Read the file line by line
    while (fgets(line, sizeof(line), file)) {

        tsp_log(TSP_LOG_INFO, "Read line: %s", line);

        char* token = strtok(line, ": \n");
        //NAME 
        if (!strcmp(token, "NAME")) {
            token = strtok(NULL, ": \n");

            tsp_log(TSP_LOG_INFO, "Problem Name: %s\n", token);
            tsp_die(TSP_DEBUG_PEDANTIC,strcmp(token, problem_name),"Error: Problem name in file '%s' does not match expected name '%s'.\n", token, problem_name);
        }

        //TYPE
        else if (!strcmp(token, "TYPE")) {
            token = strtok(NULL, ": \n");

            tsp_log(TSP_LOG_INFO, "Problem Type: %s\n", token);
            tsp_die(__TSP_NO_DEBUG,strcmp(token, "TSP"),"Error: Unsupported problem type '%s'. Only 'TSP' is supported.\n", token);
            //here tsp no debug is used because it's not a debug check but if the file format is wrong it's 
            //not possibile to continue with the execution so the program has to stop regardless of the debug level 
        }

        //COMMENT
        else if (!strcmp(token, "COMMENT")) {
            token = strtok(NULL, ":\n");
            tsp_log(TSP_LOG_INFO, "Comment: %s\n", token);
        }

        //DIMENSION
        else if (!strcmp(token, "DIMENSION")) {
            token = strtok(NULL, ": \n");
            instance->n_vertex = atoi(token);
            tsp_log(TSP_LOG_INFO, "Dimension: %d\n", instance->n_vertex);
        }

        //EDGE_WEIGHT_TYPE
        else if (!strcmp(token, "EDGE_WEIGHT_TYPE")) {
            token = strtok(NULL, ": \n");
            tsp_log(TSP_LOG_INFO, "Edge Weight Type: %s\n", token);
            tsp_die(__TSP_NO_DEBUG,strcmp(token, "EUC_2D"),"Error: Unsupported edge weight type '%s'. Only 'EUC_2D' is supported.\n", token);
        }

        //NODE_COORD_SECTION
        else if(!strcmp(token, "NODE_COORD_SECTION")){
            //done headers parsing
            tsp_log(TSP_LOG_INFO, "Start reading node coordinates...\n");
            //here i need to check that the dimension header was present and valid.
            tsp_die(__TSP_NO_DEBUG, instance->n_vertex <= 0, "Error: Invalid or missing 'DIMENSION' header.Cannot read node coordinates without a valid dimension.\n");
            break;
        }
        
        else{
            tsp_die(__TSP_NO_DEBUG,1,"Error: Unrecognized line format: '%s'. Expected headers like 'NAME', 'TYPE', 'DIMENSION', etc.\n", line);
        }


    }

    
    //allocate memory for the points
    vertex_t* points = (vertex_t*)malloc(instance->n_vertex * sizeof(vertex_t));

    tsp_die(TSP_DEBUG_BASIC,!points,"Error: Memory allocation failed for points array.\n");

        
    //read the points
    for(int i=0; i<instance->n_vertex; i++){
        char line_copy[512] = {0};

        tsp_die(__TSP_NO_DEBUG, fgets(line_copy, sizeof(line_copy), file)==NULL,"Error: Unexpected end of file while reading node coordinates.\n");
        strcpy(line, line_copy); // preserve original line for error messages

        char*   token = strtok(line, " \n");
        int     idx   = atoi(token);
        char * token_1, * token_2;

        tsp_die(__TSP_NO_DEBUG,(idx!=i+1),"Error: Node index mismatch. Expected %d but got %d.\n", i+1, idx);// TSPLIB95 indices start at 1

        token_1 = strtok(NULL, " \n");
        token_2 = strtok(NULL, " \n");

        tsp_die(__TSP_NO_DEBUG, !token_1 || !token_2, "Error: Invalid coordinate format for node %d. Expected 'index x y'. Got '%s'.\n", idx, line_copy);

        points[i].x = atof(token_1);
        points[i].y = atof(token_2);

        tsp_log(TSP_LOG_INFO, "Read vertex %d: (%lf, %lf)\n", idx, points[i].x, points[i].y);
    }

    char * ress = fgets(line, sizeof(line), file); // read the "EOF" line (optional)

    tsp_die(__TSP_NO_DEBUG,((ress != NULL) && strcmp(line, "EOF\n")),"Error: Expected 'EOF' at the end of the file, but got '%s'.\n", line);

    //if we got here without dying points contains the correct information to link
    instance->points = points;

    fclose(file);
}

void __int_permutation_to_successor(tsp_solution_t* solution){
    tsp_die(TSP_DEBUG_BASIC,solution->type != TSP_IMPL_PERMUTATION,"Error: Solution type must be TSP_IMPL_PERMUTATION to convert to successor representation.\n");

    int* successors = (int*)malloc(solution->n_vertex * sizeof(int));
    tsp_die(TSP_DEBUG_BASIC,!successors,"Error: Memory allocation failed for successor array.\n");

    for(int i=0; i<solution->n_vertex; i++){
        int current_node = solution->tour[i];
        int next_node = solution->tour[(i+1)%solution->n_vertex]; // wrap around to the start of the tour
        successors[current_node] = next_node;
    }

    free(solution->tour);
    solution->successors = successors;
    solution->type = TSP_IMPL_SUCCESSOR;
}


void __int_load_tsp_solution(tsp_instance_t* instance, tsp_solution_t* solution, const char* problem_name){

    //default values
    tsp_die(TSP_DEBUG_BASIC,(!instance || !solution),"Invalid parameters!\n");
    tsp_die(TSP_DEBUG_CAREFULL,!instance->points,"Instance must be loaded before loading a solution!\n");
    tsp_die(TSP_DEBUG_CAREFULL,solution->data || solution->n_vertex > 0,"Solution already contains a tour! Free the solution before loading a new one.\n");

    char    filepath[512] = {0};
    char    line[512]     = {0};
    FILE *  file          = NULL;
    
    enum tsp_solution_type_t out_type = solution->type; //save desired output type
    solution->type = TSP_IMPL_PERMUTATION;
    
    
    //problem_name = basename(problem_name); // avoid path traversal
    int res = snprintf(filepath, sizeof(filepath), "%s%s%s", TSP_DATA_FOLDER, problem_name, TSP_SOLUTION_SUFFIX);

    tsp_die(__TSP_NO_DEBUG,res < 0 || (long unsigned int)res >= sizeof(filepath),"Error: Problem name is too long or encoding error occurred.\n");

    file = fopen(filepath, "r");
    tsp_die(__TSP_NO_DEBUG,!file,"Error: Unable to open file '%s'. Check if the file exists and is readable.\n", filepath);

    // Read the file line by line
    while (fgets(line, sizeof(line), file)) {
        tsp_log(TSP_LOG_INFO, "Read line: %s", line);

        char* token = strtok(line, ": \n");
        //NAME 
        if (!strcmp(token, "NAME")) {
            token = strtok(NULL, ": \n");
            tsp_log(TSP_LOG_INFO, "Problem Name: %s\n", token);
        }

        //TYPE
        else if (!strcmp(token, "TYPE")) {
            token = strtok(NULL, ": \n");
            tsp_log(TSP_LOG_INFO, "Problem Type: %s\n", token);
            tsp_die(__TSP_NO_DEBUG,strcmp(token, "TOUR"),"Error: Unsupported problem type '%s'. Only 'TOUR' is supported.\n", token);
        }

        //COMMENT
        else if (!strcmp(token, "COMMENT")) {
            token = strtok(NULL, ":\n");
            tsp_log(TSP_LOG_INFO, "Comment: %s\n", token);
        }

        //DIMENSION
        else if (!strcmp(token, "DIMENSION")) {
            token = strtok(NULL, ": \n");
            solution->n_vertex = atoi(token);
            tsp_log(TSP_LOG_INFO, "Dimension: %d\n", solution->n_vertex);
        }

        //TOUR_SECTION
        else if (!strcmp(token, "TOUR_SECTION")) {
            //done headers parsing
            tsp_log(TSP_LOG_INFO, "Start reading tour...\n");
            break;
        }

        else {
            tsp_die(TSP_DEBUG_BASIC,1,"Error: Unrecognized line format: '%s'. Expected headers like 'NAME', 'TYPE', 'DIMENSION', etc.\n", line);
        }     
        
    }

        
    //allocate memory for the tour
    int* tour = (int*)malloc(solution->n_vertex * sizeof(int));
    
    if(!tour){
        tsp_die(__TSP_NO_DEBUG,1,"Error: Memory allocation failed for tour array.\n");
    }

    //read the tour
    for(int i=0; i<solution->n_vertex; i++){
        char line_copy[512] = {0};

        tsp_die(__TSP_NO_DEBUG,fgets(line_copy, sizeof(line_copy), file) == NULL,"Error: Unexpected end of file while reading tour.\n");
        
        strcpy(line, line_copy); // preserve original line for error messages

        char* token = strtok(line, " \n");

        tsp_die(__TSP_NO_DEBUG,!token,"Error: Invalid tour format for line %d. Expected 'vertex'. Got '%s'.\n",i, line_copy);

        tour[i] = atoi(token)-1; // TSPLIB95 indices start at 1, we convert to 0-based indexing

        tsp_log(TSP_LOG_INFO, "Read tour #%d: %d\n", i, tour[i]+1);
    }

    char * ress = fgets(line, sizeof(line), file); // read the "-1" line
    tsp_die(__TSP_NO_DEBUG,(ress == NULL || strcmp(line, "-1\n")),"Error: Expected '-1' at the end of the tour section, but got '%s'.\n", line);

    //if we survived tour contains the correct informations
    solution->tour = tour;
    

    //calculate the cost of the tour
    

    solution->cost = compute_cost_tour(instance, solution);
    tsp_log(TSP_LOG_INFO, "Calculated tour cost: %lf\n", solution->cost);
    

    
    //final consistency check
    tsp_die(TSP_DEBUG_BASIC,solution->n_vertex != instance->n_vertex,"Error: Solution dimension (%d) does not match instance dimension (%d).\n", solution->n_vertex, instance->n_vertex);

    //convert of required by the user
    if(out_type == TSP_IMPL_SUCCESSOR){
        __int_permutation_to_successor(solution);
    }

    check_tour(instance, solution);
    
    fclose(file);
    tsp_log(TSP_LOG_INFO,"Loading Complete!\n");

}



void load_tsp_instance_solution(tsp_instance_t* instance, tsp_solution_t* solution, const char* problem_name){
    tsp_log(TSP_LOG_INFO, "Loading TSP instance/solution from file '%s'...\n", problem_name);

    load_tsp_instance(instance, problem_name);   
    __int_load_tsp_solution(instance, solution, problem_name);
}


void init_instance(tsp_instance_t* instance, enum tsp_solution_type_t solution_type){
    tsp_log(TSP_LOG_INFO, "Initializing TSP instance...\n");

    memset(instance, 0, sizeof(tsp_instance_t));
    instance->timelimit_sec = -1; // default to unlimited time
    instance->start_time_sec = 0; // default to no start time
    init_solution(&instance->optimal_solution, solution_type);
}

void init_solution(tsp_solution_t* solution, enum tsp_solution_type_t solution_type){
    tsp_log(TSP_LOG_INFO, "Initializing TSP solution...\n");

    memset(solution, 0, sizeof(tsp_solution_t));
    solution->cost = PLUS_INF; // default to invalid cost
    solution->type = solution_type;
}

void start_timer(tsp_instance_t* instance){
    tsp_log(TSP_LOG_INFO, "Starting timer...\n");
    if(instance->start_time_sec != 0){tsp_log(TSP_LOG_WARNING, "Timer already started! Restarting timer...\n");}
    
    instance->start_time_sec = (double)time(NULL);
}

int is_time_expired(tsp_instance_t* instance){
    if(instance->timelimit_sec < 0) return 0; // time is unlimited

    double current_time_sec = (double)time(NULL);
    return (current_time_sec - instance->start_time_sec) >= instance->timelimit_sec;
}


void free_tsp_instance(tsp_instance_t* instance){
    tsp_log(TSP_LOG_INFO, "Freeing TSP instance...\n");
    if(instance){
        free(instance->points);
        free(instance->_distances);
        close_plot(instance);
        free_tsp_solution(&instance->optimal_solution);
        
        instance->points = NULL;
        instance->n_vertex = 0;
        instance->timelimit_sec = -1;
        instance->_distances = NULL;
        instance->start_time_sec = 0;
        instance->seed = 0;
    }
}

void free_tsp_solution(tsp_solution_t* solution){
    tsp_log(TSP_LOG_INFO, "Freeing TSP solution...\n");
    if(solution){
        free(solution->data);
        memset(solution, 0, sizeof(tsp_solution_t));
        solution->data = NULL;
        solution->n_vertex = 0;
        solution->cost = PLUS_INF;
    }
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


void check_optimal_tour(tsp_instance_t* instance){
    check_tour(instance, &instance->optimal_solution);
}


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
    tsp_die(TSP_DEBUG_CAREFULL,fabs(compute_cost_tour(instance,solution) - solution->cost) > EPSILON, "Cost mismatch between instance and solution!\n");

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

double __int_get_random_coord(){
    return (double) rand()/ RAND_MAX * RANDOM_BOARD_SIZE;
}


void generate_random_instance(tsp_instance_t* instance){
    tsp_log(TSP_LOG_INFO, "Generating random instance...\n");

    tsp_die(TSP_DEBUG_BASIC,    (!instance),                                "Invalid parameters!\n");
    tsp_die(TSP_DEBUG_CAREFULL, instance->points || instance->_distances,   "Instance already contains points! Free the instance before generating a new one.\n");
    tsp_die(TSP_DEBUG_CAREFULL, instance->n_vertex <= 0 ,                   "Number of vertices must be greater than 0 to generate a random instance.\n");

    srand(instance->seed);
    
    instance->points = (vertex_t*) malloc(instance->n_vertex * sizeof(vertex_t));
    tsp_die(TSP_DEBUG_BASIC, !instance->points, "Memory allocation for points failed!\n");
    

    instance->_distances = NULL;

    for(int i =0;i<instance->n_vertex; i++){
            instance->points[i].x = __int_get_random_coord();
            instance->points[i].y = __int_get_random_coord();
    }

}

void __int_swap_array_pos(int* array, int a, int b){ //funny xor gemini solution lol
    if (a == b) return; //no swap needed (also a^b=0 if a=b)
    array[a] ^= array[b];
    array[b] ^= array[a];
    array[a] ^= array[b];
}

void __int_find_best_2opt_move(tsp_instance_t* instance,int* idx_a_out, int * idx_b_out, double* delta_out){
    tsp_die(TSP_DEBUG_BASIC, !instance || !instance->points || !instance->optimal_solution.data, "Invalid input to __int_find_best_2opt_move\n");
    tsp_die(TSP_DEBUG_BASIC, instance->optimal_solution.type != TSP_IMPL_PERMUTATION, "Invalid solution type for __int_find_best_2opt_move. Expected TSP_IMPL_PERMUTATION.\n");
    tsp_die(TSP_DEBUG_BASIC, !idx_a_out || !idx_b_out || !delta_out, "Output parameters cannot be null in __int_find_best_2opt_move\n");

    double best_delta = PLUS_INF;
    int best_a_idx = -1;
    int best_b_idx = -1;

    int n = instance->optimal_solution.n_vertex;

    for(int idx_a=0; idx_a<n-1; idx_a++){
        for(int idx_b=idx_a+2; idx_b<n+(idx_a>0); idx_b++){ 
            int a = instance->optimal_solution.tour[idx_a];
            int b = instance->optimal_solution.tour[idx_b%n]; //wrap around to the start of the tour
            int a_next = instance->optimal_solution.tour[(idx_a+1)%n];
            int b_next = instance->optimal_solution.tour[(idx_b+1)%n];

            double delta = dist(a, b, instance) + dist(a_next, b_next, instance) - dist(a, a_next, instance) - dist(b, b_next, instance);
          
            if(delta < best_delta){
                best_delta = delta;
                best_a_idx = idx_a;
                best_b_idx = idx_b;
            }
        }
    }

    *idx_a_out = best_a_idx;
    *idx_b_out = best_b_idx;
    *delta_out = best_delta;
}
void __int_apply_2opt_move(tsp_instance_t* instance,int idx_a, int idx_b, double delta){
    tsp_die(TSP_DEBUG_BASIC, !instance || !instance->points || !instance->optimal_solution.data, "Invalid input to __int_apply_2opt_move\n");
    tsp_die(TSP_DEBUG_BASIC, instance->optimal_solution.type != TSP_IMPL_PERMUTATION, "Invalid solution type for __int_apply_2opt_move. Expected TSP_IMPL_PERMUTATION.\n");
    tsp_die(TSP_DEBUG_BASIC, idx_a < 0 || idx_b < 0 || idx_a >= instance->optimal_solution.n_vertex || idx_b >= instance->optimal_solution.n_vertex, "Invalid indices for __int_apply_2opt_move\n");

    int n = instance->optimal_solution.n_vertex;

    //reverse the segment between idx_a+1 and idx_b
    for(int i=0; i<=(idx_b-idx_a-1)/2; i++){
        int pos_a = (idx_a+1+i)%n;
        int pos_b = (idx_b-i)%n;
        __int_swap_array_pos(instance->optimal_solution.tour, pos_a, pos_b);
    }

    //update the cost of the optimal solution
    instance->optimal_solution.cost += delta;
}


void refining_heuristic_2opt(tsp_instance_t* instance){
    tsp_log(TSP_LOG_INFO, "Starting 2-opt Refining Heuristic...\n");

    tsp_die(TSP_DEBUG_BASIC,    !instance || !instance->points || !instance->optimal_solution.data, "Invalid input to refining_heuristic_2opt\n");
    tsp_die(TSP_DEBUG_BASIC,    instance->optimal_solution.type != TSP_IMPL_PERMUTATION,            "Invalid solution type for refining_heuristic_2opt. Expected TSP_IMPL_PERMUTATION.\n");
    
    if(is_time_expired(instance)) {
        tsp_log(TSP_LOG_RESULTS, "Time for computation expired!\n\tStopping time: [%lf]\n\tExplored nodes: [%d]\n",(double)time(NULL)-instance->start_time_sec,0); 
        return;
    }

    check_optimal_tour(instance); //check that the current solution is valid before trying to refine it

    double delta = PLUS_INF;
    
    do{
        if(is_time_expired(instance)) {
            tsp_log(TSP_LOG_RESULTS, "Time for computation expired!\n\tStopping time: [%lf]\n\tExplored nodes: [%d]\n",(double)time(NULL)-instance->start_time_sec,0); 
            return;
        }

        int idx_a, idx_b;
        __int_find_best_2opt_move(instance, &idx_a, &idx_b, &delta);

        if(delta < -EPSILON){
            __int_apply_2opt_move(instance, idx_a, idx_b, delta);
            tsp_log(TSP_LOG_RESULTS, "Applied 2-opt move: swapped edges (%d, %d) and (%d, %d) with cost improvement of %lf\n", 
                instance->optimal_solution.tour[idx_a], instance->optimal_solution.tour[(idx_a+1)%instance->optimal_solution.n_vertex],
                instance->optimal_solution.tour[idx_b%instance->optimal_solution.n_vertex], instance->optimal_solution.tour[(idx_b+1)%instance->optimal_solution.n_vertex],
                -delta);
        }

        check_optimal_tour(instance); //check that the new solution is valid after applying the move
        if(rand()%10==0){
            plot_tsp_optimal_solution(instance); 
        }
        tsp_log(TSP_LOG_INFO, "Current optimal solution cost: %lf\n", instance->optimal_solution.cost);
        ///sleep(1); //slow down the execution to make it easier to see the improvements in the plot and logs
    }while (delta < 0);

    tsp_log(TSP_LOG_RESULTS, "No improving 2-opt move found! Local optimum reached.\n");
}



//this moves the solution from src to dest without copying the tour array (to avoid memory leaks and double free) and leaves src in a valid but empty state
void __int_move_solution(tsp_solution_t* dest, tsp_solution_t* src){
    tsp_die(TSP_DEBUG_BASIC, !dest || !src, "Invalid input to __int_move_solution\n");

    free_tsp_solution(dest); //free the destination solution to avoid memory leaks

    dest->cost = src->cost;
    dest->n_vertex = src->n_vertex;
    dest->successors = src->successors;
    dest->type = src->type;

    src->n_vertex = 0;
    src->successors = NULL; //avoid double free
    src->cost = PLUS_INF;
}

// return 0 if no swap was done, 1 if the optimal solution was updated
int __int_swap_if_new_optimal_found(tsp_solution_t* optimal, tsp_solution_t* candidate) {
    tsp_die(TSP_DEBUG_BASIC, !optimal || !candidate, "Invalid input to __int_swap_if_new_optimal_found\n");

    if (!(candidate->cost < optimal->cost)) return 0;

    __int_move_solution(optimal, candidate);
    return 1; 
}

//greedy construction of nearest neighbor
void __int_nearest_neighbor_heuristic(tsp_instance_t* instance, tsp_solution_t* solution, int starting_node){

    tsp_die(TSP_DEBUG_BASIC,    !instance || !solution || !instance->points || solution->data,  "Invalid input to __int_nearest_neighbor_heuristic\n");
    tsp_die(TSP_DEBUG_BASIC,    solution->type != TSP_IMPL_PERMUTATION,                         "Invalid solution type for __int_nearest_neighbor_heuristic. Expected TSP_IMPL_PERMUTATION.\n");
    tsp_die(TSP_DEBUG_BASIC, starting_node < 0 || starting_node >= instance->n_vertex,       "Invalid starting node index for __int_nearest_neighbor_heuristic\n");
 
    solution->n_vertex = instance->n_vertex;
    solution->tour = (int*)malloc(instance->n_vertex * sizeof(int));
    solution->cost = 0.0;
    
    tsp_die(TSP_DEBUG_BASIC, !solution->tour, "Memory allocation for shuffled_starting_nodes failed!\n");
    
    for(int j=0; j<instance->n_vertex; j++){
        solution->tour[j]=j;
    }

    __int_swap_array_pos(solution->tour, 0, starting_node);
    

    for(int i=0; i<instance->n_vertex-1;i++){

        double minimum_distance = PLUS_INF;
        int minimum_index = -1;

        for(int j=i+1; j<instance->n_vertex;j++){

            double d = dist(solution->tour[i],solution->tour[j],instance);
            if(d < minimum_distance){
                minimum_distance = d;
                minimum_index = j; //tour index containing the minimum distance element
            }
        }
        tsp_die(TSP_DEBUG_BASIC, minimum_index==-1,"Minimum vertex wasn't found\n");
        
        solution->cost+=minimum_distance;
        __int_swap_array_pos(solution->tour, i+1, minimum_index);
    }

    solution->cost+=dist(solution->tour[solution->n_vertex-1], solution->tour[0], instance);
}

//shuffles a an array long n
void __int_shuffle(int *array, int n) {
    if (n > 1) {
        for (int i = 0; i < n - 1; i++) {
        
            int j = i + rand() / (RAND_MAX / (n - i) + 1);
            
            int tmp = array[j];
            array[j] = array[i];
            array[i] = tmp;
        }
    }
}

//initilizes an array and shuffles it (random permutation)
void __int_make_random_permutation(int * array, int n){
    for(int i=0; i<n; i++){ array[i]=i;}
    __int_shuffle(array,n);
}

//greedy construction of nearest neighbor
void nearest_neighbor_heuristic(tsp_instance_t* instance){
    tsp_log(TSP_LOG_INFO, "Starting Nearest Neighbor Heuristic...\n");

    tsp_die(TSP_DEBUG_BASIC,    !instance || !instance->points,                          "Invalid input to compute NN Heuristic\n");
    tsp_die(TSP_DEBUG_CAREFULL, instance->optimal_solution.type != TSP_IMPL_PERMUTATION, "Invalid solution type for nearest_neighbor_heuristic. Expected TSP_IMPL_PERMUTATION.\n");
    
    if(is_time_expired(instance)) {
        tsp_log(TSP_LOG_RESULTS, "Time for computation expired!\n\tStopping time: [%lf]\n\tExplored nodes: [%d]\n",(double)time(NULL)-instance->start_time_sec,0); 
        return;
    }
    
    int* shuffled_starting_nodes = (int*)malloc(instance->n_vertex * sizeof(int));
    tsp_die(TSP_DEBUG_BASIC,    !shuffled_starting_nodes, "Memory allocation for shuffled_starting_nodes failed!\n");


    __int_make_random_permutation(shuffled_starting_nodes, instance->n_vertex);
 
    for(int i=0;i<instance->n_vertex;i++){

        tsp_solution_t current_solution;
        init_solution(&current_solution, instance->optimal_solution.type); 
        
        __int_nearest_neighbor_heuristic(instance, &current_solution, shuffled_starting_nodes[i]);
        check_tour(instance, &current_solution);

        int swap_done = __int_swap_if_new_optimal_found(&instance->optimal_solution,  &current_solution);

        free_tsp_solution(&current_solution);
        
        //convenient time to check if we need to stop the computation without causing memory leaks        
        if(is_time_expired(instance)) {
            tsp_log(TSP_LOG_RESULTS, "Time for computation expired!\n\tStopping time: [%lf]\n\tExplored nodes: [%d]\n",(double)time(NULL)-instance->start_time_sec,i);
            break;
        } 

        if(swap_done && is_plot_open(instance))
            plot_tsp_optimal_solution(instance);
    }

    free(shuffled_starting_nodes);

    tsp_die(TSP_DEBUG_CAREFULL,!instance->optimal_solution.tour,"No solution found!\n");
    tsp_log(TSP_LOG_INFO, "Nearest Neighbor Heuristic completed!\n");
}


//START GEMINI-SLOP

// 1. Cross product using your vertex_t struct
// Returns > 0 if O-A-B make a left turn (counter-clockwise)
// Returns < 0 if they make a right turn (clockwise)
// Returns 0 if they are collinear
double __cross_product(vertex_t O, vertex_t A, vertex_t B) {
    return (A.x - O.x) * (B.y - O.y) - (A.y - O.y) * (B.x - O.x);
}

// 2. Helper struct: used to keep track of the original node ID during qsort
typedef struct {
    int id;
    vertex_t v;
} hull_point_t;

// Comparator for qsort (sorts by X, then by Y)
int __cmp_points(const void* a, const void* b) {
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
void __int_convex_hull(tsp_instance_t* instance, tsp_solution_t* solution) {
    int n = instance->n_vertex;
    solution->n_vertex = n;
    solution->successors = (int*)malloc(n * sizeof(int));
    solution->cost=0;

    // A. INITIALIZATION
    // Strictly set ALL successors to -1 (nodes not in the cycle) and reset the cost
    for (int i = 0; i < n; i++) {
        solution->successors[i] = -1;
    }
    solution->cost = 0.0;

    if (n < 3) return; // Return m=0 if there are not enough points for a cycle

    // B. COPY POINTS FOR SORTING
    hull_point_t* pts = (hull_point_t*)malloc(n * sizeof(hull_point_t));
    for (int i = 0; i < n; i++) {
        pts[i].id = i;
        // Assign values directly to your vertex_t struct
        pts[i].v.x = instance->points[i].x; 
        pts[i].v.y = instance->points[i].y;
    }

    // C. SORTING (O(n log n))
    qsort(pts, n, sizeof(hull_point_t), __cmp_points);

    // D. MONOTONE CHAIN ALGORITHM
    int* hull = (int*)malloc(2 * n * sizeof(int));
    int k = 0;

    // Build Lower Hull
    for (int i = 0; i < n; i++) {
        while (k >= 2 && __cross_product(pts[hull[k-2]].v, pts[hull[k-1]].v, pts[i].v) <= 0) {
            k--;
        }
        hull[k++] = i;
    }

    // Build Upper Hull
    for (int i = n - 2, t = k + 1; i >= 0; i--) {
        while (k >= t && __cross_product(pts[hull[k-2]].v, pts[hull[k-1]].v, pts[i].v) <= 0) {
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
        
        solution->successors[current_node] = next_node;
        solution->cost += dist(current_node, next_node, instance); 
    }

    // F. CLEANUP AND RETURN
    free(pts);
    free(hull);
}

//inserts node b after node a in solution that supports successors representation
void __int_insert_successors_node(int a, int b,tsp_solution_t * solution){
    tsp_die(TSP_DEBUG_BASIC, !solution || !solution->successors || solution->type != TSP_IMPL_SUCCESSOR, "Invalid input to __int_insert_\n");
    
    int n = solution->n_vertex;

    tsp_die(TSP_DEBUG_BASIC, a>=n || a<0 || b>=n || b<0, "Invalid indexes!\n");
    tsp_die(TSP_DEBUG_BASIC, solution->successors[a]==-1, "Wrong insertion index!\n");

    //a->c => a->b->c
    int c = solution->successors[a];
    solution->successors[a] = b;
    solution->successors[b] = c;
}

//END GEMINI-SLOP

void __int_longest_edge(tsp_instance_t* instance, tsp_solution_t* solution){
    tsp_die(TSP_DEBUG_BASIC, !instance || !instance->points || !solution || solution->type!=TSP_IMPL_SUCCESSOR, "Invalid input to __int_longest_edge\n");
    tsp_die(TSP_DEBUG_BASIC,instance->n_vertex<2,"No cycle is possible!\n");

    int n = instance->n_vertex;
    solution->n_vertex = n;
    solution->successors = (int*)malloc(n * sizeof(int));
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

    solution->cost=max_distance;

    tsp_die(TSP_DEBUG_PEDANTIC, a==-1 || b==-1, "No longest edge found!\n");

    for(int i=0; i<n; i++){
        solution->successors[i]=-1;
    }  
    solution->successors[a]=b;
    solution->successors[b]=a;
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

//internal helper function for updating the cache
void __int_calculate_best_inserting_arc(tsp_instance_t* instance, tsp_solution_t* solution, int node_to_insert, tsp_em_cache_t* cache) {
    
    double min_val = PLUS_INF;
    int best_node = -1;
    
    // Usa cache->partition e cache->curr_m
    for (int j = 0; j < cache->curr_m; j++) {
        int iter_node = cache->partition[j];
        int next_node = solution->successors[iter_node]; 
        
        double val = dist(iter_node, node_to_insert, instance) + 
                     dist(node_to_insert, next_node, instance) - 
                     dist(iter_node, next_node, instance);
                     
        if (val < min_val) {
            min_val = val;
            best_node = iter_node;
        }
    }
    
    cache->best_extra_mileage[node_to_insert] = min_val;
    cache->best_insertion_node[node_to_insert] = best_node;
}

void __int_update_cache(tsp_instance_t* instance, tsp_solution_t* solution, int insertion_node, int entering_node, int old_successor, tsp_em_cache_t* cache){
    int n = instance->n_vertex;
    
    //for each node outside the partition there are 2 new position to be inserted between insertion_node and entering_node, between entering_node and old_successor
    //if one of the two has lower cost than the old best you need to update the ds
    for(int j=cache->curr_m; j<n;j++){
        int curr_node = cache->partition[j]; 
        if(cache->best_insertion_node[curr_node] == insertion_node) {
            __int_calculate_best_inserting_arc(instance, solution, curr_node, cache);
        }
        else{
            double extra_mileage = dist(insertion_node, curr_node, instance)+dist(curr_node, entering_node, instance)-dist(insertion_node,entering_node,instance);

            if(extra_mileage<cache->best_extra_mileage[curr_node]){
                cache->best_extra_mileage[curr_node]=extra_mileage;
                cache->best_insertion_node[curr_node]=insertion_node;
            }

            extra_mileage = dist(entering_node, curr_node, instance)+dist(curr_node, old_successor, instance)-dist(entering_node,old_successor,instance);

            if(extra_mileage<cache->best_extra_mileage[curr_node]){
                cache->best_extra_mileage[curr_node]=extra_mileage;
                cache->best_insertion_node[curr_node]=entering_node;
            }
        }
        
    }
}

void __int_insert_node_in_cycle(tsp_solution_t* solution, int insertion_node, int entering_node, double extra_mileage) {
    
    int old_successor = solution->successors[insertion_node];
    
    solution->successors[insertion_node] = entering_node;
    solution->successors[entering_node] = old_successor;

    solution->cost += extra_mileage;
}

void __int_init_cache(tsp_instance_t* instance, tsp_solution_t* solution, tsp_em_cache_t* cache){
    int n =solution->n_vertex;
    cache->partition = (int*)malloc(n * sizeof(int));
    cache->best_insertion_node = (int*)malloc(n * sizeof(int));
    cache->best_extra_mileage = (double*)malloc(n*sizeof(double));

    //We create a partition of nodes [A,B], A contains the m cycle nodes given by the convex_hull heuristic, while B contains all the other nodes
    int back = n-1;
    int init_m = 0;
    for(int i=0; i<n; i++){ 
        if(solution->successors[i] !=-1){ //as a convention if the node i is not included in the m-cycle its successor value is -1
            cache->partition[init_m++]=i; 
        }
        else{
            cache->partition[back--]=i; 
        }
    }

    cache->curr_m=init_m;

    //Initialize the data structures after the m cycle is given
    //already inserted nodes (m-cycle) have non invalid values in the ds
    for(int i=0; i<cache->curr_m;i++){
        int curr_node = cache->partition[i];
        cache->best_insertion_node[curr_node]=-1;
        cache->best_extra_mileage[curr_node]=PLUS_INF;
    }

    for(int i=cache->curr_m; i<n;i++){
        int curr_node = cache->partition[i]; //current node to evaluate (in the set of nodes outside the cycle)
        __int_calculate_best_inserting_arc(instance, solution, curr_node, cache);
    }
}

void free_cache(tsp_em_cache_t* cache){
    free(cache->best_insertion_node);
    free(cache->best_extra_mileage);
    free(cache->partition);
}

//greedy construction of the extra mileage heuristic using successors representation
void extra_mileage_heuristic(tsp_instance_t* instance, enum tsp_extra_mileage_init_type_t init_type){
    tsp_log(TSP_LOG_INFO, "Starting Extra Mileage Heuristic...\n");
    tsp_die(TSP_DEBUG_BASIC, !instance|| !instance->points, "Invalid arguments for extra mileage: null instance or uninitialized points\n");

    tsp_solution_t solution;
    init_solution(&solution, TSP_IMPL_SUCCESSOR);

    switch(init_type){
        case TSP_CONVEX_HULL:
            __int_convex_hull(instance, &solution);
            break;
        case TSP_LONGEST_EDGE:
            __int_longest_edge(instance, &solution);
            break;
        default:
            tsp_die(TSP_DEBUG_BASIC,1,"INVALID INIT TYPE\n");

    } 
    
    int curr_m = 0;
    //init data space of solution that will be released in any case in free solution
    int n = instance->n_vertex;
    solution.n_vertex = n;
    solution.successors = (int*)malloc(n * sizeof(int));
    solution.cost=0;

    __int_convex_hull(instance, &solution); //good initialization of the m-cycle

    tsp_em_cache_t cache;
    __int_init_cache(instance, &solution, &cache);

    //Insert nodes outside of the m-cycle
    for(int i=cache.curr_m; i<n;i++){
        int insertion_node=-1;
        int entering_node=-1;
        int best_j = -1; //keep track of the swap position for the partition
        double extra_mileage=PLUS_INF;

        //find best extra mileage
        for(int j=cache.curr_m;j<n;j++){
            if(extra_mileage>cache.best_extra_mileage[cache.partition[j]]){
                extra_mileage = cache.best_extra_mileage[cache.partition[j]];
                insertion_node = cache.best_insertion_node[cache.partition[j]];
                entering_node = cache.partition[j];
                best_j=j;
            }
        }
        
        tsp_die(TSP_DEBUG_BASIC, insertion_node==-1 || entering_node==-1 || best_j==-1 || extra_mileage==PLUS_INF,"No insertion node found for node: %i, at iteration %i\n",cache.partition[i],i);
        
        //add entering node in the cycle
        int old_successor = solution.successors[insertion_node]; 
        
        __int_insert_node_in_cycle(&solution, insertion_node, entering_node, extra_mileage);

        cache.best_insertion_node[entering_node]=-1;
        cache.best_extra_mileage[entering_node]=PLUS_INF;

        //swap in the partition and update curr_m
        __int_swap_array_pos(cache.partition, best_j, cache.curr_m++);

        __int_update_cache(instance, &solution, insertion_node, entering_node, old_successor, &cache);
    }

    __int_swap_if_new_optimal_found(&instance->optimal_solution,&solution);

    free_cache(&cache);
}