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


void __int_load_tsp_solution(tsp_instance_t* instance, tsp_solution_t* solution, const char* problem_name){

        //default values
        tsp_die(TSP_DEBUG_BASIC,(!instance || !solution),"Invalid parameters!\n");
        tsp_die(TSP_DEBUG_CAREFULL,!instance->points,"Instance must be loaded before loading a solution!\n");
        tsp_die(TSP_DEBUG_CAREFULL,solution->successors || solution->n_vertex > 0,"Solution already contains a tour! Free the solution before loading a new one.\n");

        char    filepath[512] = {0};
        char    line[512]     = {0};
        FILE *  file          = NULL;
        int previous_tour_node = -1; //invalid node since tour indexes are greater or equal to 0
        int first_tour_node;
        
        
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
        int* successors = (int*)malloc(solution->n_vertex * sizeof(int));
        
        if(!successors){
            tsp_die(__TSP_NO_DEBUG,1,"Error: Memory allocation failed for tour array.\n");
        }
        //read the tour

        
        for(int i=0; i<solution->n_vertex; i++){
            int current_node;
            char line_copy[512] = {0};

            tsp_die(__TSP_NO_DEBUG,fgets(line_copy, sizeof(line_copy), file) == NULL,"Error: Unexpected end of file while reading tour.\n");
            
            strcpy(line, line_copy); // preserve original line for error messages

            char* token = strtok(line, " \n");

            tsp_die(__TSP_NO_DEBUG,!token,"Error: Invalid tour format for line %d. Expected 'vertex'. Got '%s'.\n",i, line_copy);
            
            current_node=atoi(token)-1;// TSPLIB95 indices start at 1, we convert to 0-based indexing

            if (i == 0) {
                first_tour_node = current_node;
            } 
            else {
                successors[previous_tour_node] = current_node;
                tsp_log(TSP_LOG_INFO, "Read tour #%d: %d\n", i, successors[previous_tour_node]+1);
            }
            previous_tour_node = current_node;

        }

        successors[previous_tour_node]=first_tour_node; //close the tour

        char * ress = fgets(line, sizeof(line), file); // read the "-1" line
        tsp_die(__TSP_NO_DEBUG,(ress == NULL || strcmp(line, "-1\n")),"Error: Expected '-1' at the end of the tour section, but got '%s'.\n", line);

        //if we survived tour contains the correct informations
        solution->successors = successors;
        

        //calculate the cost of the tour
        
        solution->cost = compute_cost_tour(instance, solution);
        tsp_log(TSP_LOG_INFO, "Calculated tour cost: %lf\n", solution->cost);
        

        
        //final consistency check
        tsp_die(TSP_DEBUG_BASIC,solution->n_vertex != instance->n_vertex,"Error: Solution dimension (%d) does not match instance dimension (%d).\n", solution->n_vertex, instance->n_vertex);

        for(int i=0; i<solution->n_vertex && DEBUG >= TSP_DEBUG_BASIC; i++){
            int idx = solution->successors[i];
            tsp_die(TSP_DEBUG_BASIC,idx < 0 || idx >= instance->n_vertex,"Error: Tour vertex index out of bounds at position %d. Got %d, but expected between 0 and %d.\n", i, idx, instance->n_vertex - 1);
        }

        check_tour(instance, solution);
        tsp_log(TSP_LOG_INFO,"Loading Complete!\n");
        
        fclose(file);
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
        free(solution->successors);
        memset(solution, 0, sizeof(tsp_solution_t));
        solution->successors = NULL;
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

double compute_cost_tour(tsp_instance_t* instance, tsp_solution_t* solution){
    tsp_die(TSP_DEBUG_CAREFULL,!instance || !solution || !instance->points || !solution->successors, "Invalid input to compute_cost_tour\n");

    double real_cost = 0;
    int n = solution->n_vertex;

    for(int i=0 ; i< n; i++){
        real_cost += dist(i,solution->successors[i], instance);
    }

    tsp_log(TSP_LOG_RESULTS,"Cost tour: %lf!\n", real_cost);
    return real_cost;
}

void check_optimal_tour(tsp_instance_t* instance){
    check_tour(instance, &instance->optimal_solution);
}

//maybe add a way to stop to some errors
//HAS TO CHECK FOR DISCONNECTED COMPONENTS (maybe change tour DS into a successor DS)
void check_tour(tsp_instance_t* instance, tsp_solution_t* solution){
    if(DEBUG==__TSP_NO_DEBUG){return;} //IF DEBUG LEVEL IS TOO LOW SKIP ALL CHECKS
    
    tsp_die(TSP_DEBUG_CAREFULL,!instance || !solution || !instance->points || !solution->successors, "Invalid input to compute_cost_tour\n");
    tsp_die(TSP_DEBUG_BASIC,solution->n_vertex != instance->n_vertex, "Inconsistent number of vertices between instance and solution\n");

    int* visited = (int *)calloc(instance->n_vertex, sizeof(int));
    tsp_die(TSP_DEBUG_BASIC,!visited,"Memory allocation failed for visited array.\n");
    
    
    int current = 0; //starting node
    for(int i=0 ; i< instance->n_vertex; i++){
        visited[current]++;
        tsp_die(TSP_DEBUG_CAREFULL,visited[current]!=1,"A node was visited more than once!\n");
        current=solution->successors[current];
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

    tsp_die(TSP_DEBUG_BASIC,(!instance),"Invalid parameters!\n");
    tsp_die(TSP_DEBUG_CAREFULL, instance->points || instance->_distances ,"Instance already contains points! Free the instance before generating a new one.\n");
    tsp_die(TSP_DEBUG_CAREFULL, instance->n_vertex <= 0 ,"Number of vertices must be greater than 0 to generate a random instance.\n");

    

    srand(instance->seed);
    
    instance->points = (vertex_t*) malloc(instance->n_vertex * sizeof(vertex_t));
    tsp_die(TSP_DEBUG_BASIC, !instance->points, "Memory allocation for points failed!\n");
    

    instance->_distances = NULL;

    for(int i =0;i<instance->n_vertex; i++){
            instance->points[i].x = __int_get_random_coord();
            instance->points[i].y = __int_get_random_coord();
    }

}

void __int_swap_tour_nodes(int* tour, int a, int b){ //funny xor gemini solution lol
    if (a == b) return; //no swap needed (also a^b=0 if a=b)
    tour[a] ^= tour[b];
    tour[b] ^= tour[a];
    tour[a] ^= tour[b];
}

//this moves the solution from src to dest without copying the tour array (to avoid memory leaks and double free) and leaves src in a valid but empty state
void __int_move_solution(tsp_solution_t* dest, tsp_solution_t* src){
    tsp_die(TSP_DEBUG_BASIC, !dest || !src, "Invalid input to __int_move_solution\n");

    free_tsp_solution(dest); //free the destination solution to avoid memory leaks

    dest->cost = src->cost;
    dest->n_vertex = src->n_vertex;
    dest->successors = src->successors;

    src->n_vertex = 0;
    src->successors = NULL; //avoid double free
    src->cost = PLUS_INF;
}

// return 0 if no swap was done, 1 if the optimal solution was updated
int __int_swap_if_new_optimal_found(tsp_solution_t* optimal, tsp_solution_t* current) {
    if (!(current->cost < optimal->cost)) return 0;

    free(optimal->successors);
    optimal->cost = current->cost;
    optimal->n_vertex = current->n_vertex;
    optimal->successors = current->successors;

    current->successors = NULL; 
    current->cost = PLUS_INF;
    current->n_vertex = 0; 

    return 1; 
}

//greedy construction of nearest neighbor
void __int_nearest_neighbor_heuristic(tsp_instance_t* instance, tsp_solution_t* solution, int starting_node){
    tsp_die(TSP_DEBUG_BASIC,!instance || !solution || !instance->points || !solution->successors, "Invalid input to compute NN Heuristic\n");

    int n = instance->n_vertex;
    int* tour_partition = (int*)malloc(n * sizeof(int));
    tsp_die(TSP_DEBUG_BASIC, !tour_partition, "Memory allocation for tour_partition failed!\n");

    for(int i=0; i<n; i++){
        tour_partition[i]=i;
    }
    
    __int_swap_tour_nodes(tour_partition, 0, starting_node);
    double minimum_distance;
    int minimum_index;

    for(int i=0; i<n-1;i++){
        minimum_distance=PLUS_INF;
        minimum_index=-1;
        for(int j=i+1; j<n;j++){
            double d =dist(tour_partition[i],tour_partition[j],instance);
            if(d < minimum_distance){
                minimum_distance = d;
                minimum_index = j; //tour index containing the minimum distance element
            }
        }
        tsp_die(TSP_DEBUG_CAREFULL, minimum_index==-1,"Minimum vertex wasn't found\n");
        
        solution->successors[tour_partition[i]]=tour_partition[minimum_index];
        solution->cost+=minimum_distance;
        __int_swap_tour_nodes(tour_partition, i+1, minimum_index);
    }

    //closes tour
    solution->successors[tour_partition[n-1]] = starting_node;
    solution->cost += dist(tour_partition[n-1], starting_node, instance);

    free(tour_partition);
}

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

void nearest_neighbor_heuristic(tsp_instance_t* instance){
    tsp_log(TSP_LOG_INFO, "Starting Nearest Neighbor Heuristic...\n");

    tsp_die(TSP_DEBUG_BASIC, !instance || !instance->points, "Invalid input to compute NN Heuristic\n");
    
    if(is_time_expired(instance)) {
        tsp_log(TSP_LOG_RESULTS, "Time for computation expired!\n\tStopping time: [%lf]\n\tExplored nodes: [%d]\n",(double)time(NULL)-instance->start_time_sec,0); 
        return;
    }
    
    
    tsp_solution_t current_solution;
    current_solution.n_vertex = instance->n_vertex;
    current_solution.successors = (int*)malloc(instance->n_vertex * sizeof(int));

    int* shuffled_starting_nodes = (int*)malloc(instance->n_vertex * sizeof(int));
    tsp_die(TSP_DEBUG_BASIC, !shuffled_starting_nodes || !current_solution.successors, "Memory allocation for shuffled_starting_nodes failed!\n");

    for(int i=0; i<instance->n_vertex; i++){ //fills the array with numbers to be shuffled
            shuffled_starting_nodes[i]=i;
    }

    __int_shuffle(shuffled_starting_nodes, instance->n_vertex);


    int i; //we declare the # cycles outside of the scope to keep the value
    for(i=0;i<instance->n_vertex;i++){
        if(current_solution.successors==NULL){
            current_solution.successors = (int*)malloc(instance->n_vertex * sizeof(int));
            current_solution.n_vertex=instance->n_vertex;
            tsp_die(TSP_DEBUG_BASIC, !current_solution.successors, "Memory allocation for shuffled_starting_nodes failed!\n");
            memset(current_solution.successors, 0, instance->n_vertex * sizeof(int));
        }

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

        if(swap_done && instance->gnuplotPipe)
            plot_tsp_optimal_solution(instance);
    }

    free(shuffled_starting_nodes);
    if(current_solution.successors) free(current_solution.successors); //if the pointer isn't used then free the memory to avoid memory leak
    
    tsp_die(TSP_DEBUG_CAREFULL,!instance->optimal_solution.successors,"No solution found!\n");
}
