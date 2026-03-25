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
    solution->data = successors;
    solution->type = TSP_IMPL_SUCCESSOR;
}

void __int_successor_to_permutation(tsp_solution_t* solution){
    tsp_die(TSP_DEBUG_BASIC,solution->type != TSP_IMPL_SUCCESSOR,"Error: Solution type must be TSP_IMPL_SUCCESSOR to convert to permutation representation.\n");

    int* tour = (int*)malloc(solution->n_vertex * sizeof(int));
    tsp_die(TSP_DEBUG_BASIC,!tour,"Error: Memory allocation failed for successor array.\n");

    int current_node = 0;
    tour[0] = current_node;
    
    for(int i = 1; i < solution->n_vertex; i++){
        current_node = solution->successors[current_node];
        tour[i] = current_node;
    }

    free(solution->successors);
    solution->data = tour;
    solution->type = TSP_IMPL_PERMUTATION;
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
    instance->fraction_time_for_greedy_sol = 1; // default to using all of the time for the greedy solution
    instance->greedy_sol_type = TSP_NEAREST_NEIGHBOR; // default greedy solution type
    instance->refining_sol_type = TSP_NO_REFINING; // default refining solution type
    instance->generate_randomly = 1; // default to generate random instance
    init_solution(&instance->optimal_solution, solution_type);
}

void init_solution(tsp_solution_t* solution, enum tsp_solution_type_t solution_type){
    tsp_log(TSP_LOG_INFO, "Initializing TSP solution...\n");

    memset(solution, 0, sizeof(tsp_solution_t));
    solution->cost = PLUS_INF; // default to invalid cost
    solution->type = solution_type;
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
