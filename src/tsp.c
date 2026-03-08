#include "tsp.h"




int load_tsp_instance(tsp_instance_t* instance, const char* problem_name) {

    //default values
    instance->n_vertex      = 0;
    instance->points        = NULL;
    instance->timelimit_sec = STD_TIMELIMIT;
    instance->_distances        = NULL;

    char    filepath[512] = {0};
    char    line[512]     = {0};
    FILE *  file          = NULL;
    int     do_print      = (VERBOSE >= TSP_LOG_INFO) ? 1 : 0;
    int     out_code      = TSP_OK;

    //problem_name = basename(problem_name); // avoid path traversal
    int res = snprintf(filepath, sizeof(filepath), "%s%s%s", TSP_DATA_FOLDER, problem_name, TSP_ISTANCE_SUFFIX);
    if(res < 0 || (long unsigned int)res >= sizeof(filepath)) {
        if(VERBOSE >= TSP_LOG_ERROR) {
            printf("Error: Problem name is too long or encoding error occurred.\n");
        }
        return TSP_FILE_ERROR;
    }


    file = fopen(filepath, "r");
    if (!file) {
        if(VERBOSE >= TSP_LOG_ERROR) {
            printf("Error: Unable to open file '%s'. Check if the file exists and is readable.\n", filepath);
        }
        return TSP_FILE_ERROR;
    }

    
    // Read the file line by line
    while (fgets(line, sizeof(line), file)) {

        if(do_print) { printf("Read line: %s", line);}

        char* token = strtok(line, ": \n");
        //NAME 
        if (!strcmp(token, "NAME")) {
            token = strtok(NULL, ": \n");
            if(do_print) { printf("Problem Name: %s\n", token);}
            if(strcmp(token, problem_name)){
                if(VERBOSE >= TSP_LOG_ERROR) {printf("Error: Problem name in file '%s' does not match expected name '%s'.\n", token, problem_name);}
                out_code = TSP_INVALID_FORMAT;
                break;
            }
        }

        //TYPE
        else if (!strcmp(token, "TYPE")) {
            token = strtok(NULL, ": \n");
            if(do_print) { printf("Problem Type: %s\n", token);}
            if(strcmp(token, "TSP")){
                if(VERBOSE >= TSP_LOG_ERROR) {printf("Error: Unsupported problem type '%s'. Only 'TSP' is supported.\n", token);}
                out_code = TSP_TYPE_NOT_SUPPORTED;
                break;
            }
        }

        //COMMENT
        else if (!strcmp(token, "COMMENT")) {
            token = strtok(NULL, ":\n");
            if(do_print) { printf("Comment: %s\n", token);}
        }

        //DIMENSION
        else if (!strcmp(token, "DIMENSION")) {
            token = strtok(NULL, ": \n");
            instance->n_vertex = atoi(token);
            if(do_print) { printf("Dimension: %d\n", instance->n_vertex);}
        }

        //EDGE_WEIGHT_TYPE
        else if (!strcmp(token, "EDGE_WEIGHT_TYPE")) {
            token = strtok(NULL, ": \n");
            if(do_print) { printf("Edge Weight Type: %s\n", token);}
            if(strcmp(token, "EUC_2D")){
                if(VERBOSE >= TSP_LOG_ERROR) {printf("Error: Unsupported edge weight type '%s'. Only 'EUC_2D' is supported.\n", token);}
                out_code = TSP_TYPE_NOT_SUPPORTED;
                break;
            }
        }

        //NODE_COORD_SECTION
        else if(!strcmp(token, "NODE_COORD_SECTION")){
            //done headers parsing
            if(do_print){ printf("Start reading node coordinates...\n");}
            //here i need to check that the dimension header was present and valid.
            if(instance->n_vertex <= 0){
                if(VERBOSE >= TSP_LOG_ERROR) {printf("Error: Invalid or missing 'DIMENSION' header.Cannot read node coordinates without a valid dimension.\n");}
                out_code = TSP_INVALID_FORMAT;
                break;
            }
            break;
        }
        
        else{
            out_code = TSP_INVALID_FORMAT;
            if(VERBOSE >= TSP_LOG_ERROR) {printf("Error: Unrecognized line format: '%s'. Expected headers like 'NAME', 'TYPE', 'DIMENSION', etc.\n", line);}
        }


    }

    if(out_code == TSP_OK){
        //allocate memory for the points
        vertex_t* points = (vertex_t*)malloc(instance->n_vertex * sizeof(vertex_t));
        
        if(points){
            //read the points
            for(int i=0; i<instance->n_vertex; i++){
                char line_copy[512] = {0};
                if(fgets(line_copy, sizeof(line_copy), file) == NULL){ 
                    if(VERBOSE >= TSP_LOG_ERROR) {printf("Error: Unexpected end of file while reading node coordinates.\n");} 
                    out_code = TSP_INVALID_FORMAT; break;
                }
                strcpy(line, line_copy); // preserve original line for error messages

                char*   token = strtok(line, " \n");
                int     idx   = atoi(token);
                char * token_1, * token_2;

                if(idx != i+1){ // TSPLIB95 indices start at 1
                    if(VERBOSE >= TSP_LOG_ERROR) {printf("Error: Node index mismatch. Expected %d but got %d.\n", i+1, idx);}
                    out_code = TSP_INVALID_FORMAT; break;
                }

                token_1 = strtok(NULL, " \n");
                token_2 = strtok(NULL, " \n");

                if(!token_1 || !token_2){
                    if(VERBOSE >= TSP_LOG_ERROR) {printf("Error: Invalid coordinate format for node %d. Expected 'index x y'. Got '%s'.\n", idx, line_copy);}
                    out_code = TSP_INVALID_FORMAT; break;
                }

                points[i].x = atof(token_1);
                points[i].y = atof(token_2);

                if(do_print) { printf("Read vertex %d: (%lf, %lf)\n", idx, points[i].x, points[i].y);}
            }

            char * ress = fgets(line, sizeof(line), file); // read the "EOF" line (optional)
            if(((ress != NULL) && strcmp(line, "EOF\n")) && out_code == TSP_OK){
                if(VERBOSE >= TSP_LOG_ERROR) {printf("Error: Expected 'EOF' at the end of the file, but got '%s'.\n", line);}
                out_code = TSP_INVALID_FORMAT;
            }
           
        }
        else{
            if(VERBOSE >= 5) {printf("Error: Memory allocation failed for points array.\n");}
            out_code = TSP_MEMORY_CORRUPTION;
        }

        if(out_code == TSP_OK){
            instance->points = points;
        }
        else{
            free(points);
            points = NULL;
        }
    }

    fclose(file);
    return out_code;
}


int __int_load_tsp_solution(tsp_instance_t* instance, tsp_solution_t* solution, const char* problem_name){

    //default values
    solution->n_vertex = 0;
    solution->tour     = NULL;
    solution->cost     = 0;

    char    filepath[512] = {0};
    char    line[512]     = {0};
    FILE *  file          = NULL;
    int     do_print      = (VERBOSE >= TSP_LOG_INFO) ? 1 : 0;
    int     out_code      = TSP_OK;
    
    //problem_name = basename(problem_name); // avoid path traversal
    int res = snprintf(filepath, sizeof(filepath), "%s%s%s", TSP_DATA_FOLDER, problem_name, TSP_SOLUTION_SUFFIX);
    if(res < 0 || (long unsigned int)res >= sizeof(filepath)) {
        if(VERBOSE >= TSP_LOG_ERROR) {
            printf("Error: Problem name is too long or encoding error occurred.\n");
        }
        return TSP_FILE_ERROR;
    }

    file = fopen(filepath, "r");
    if (!file) {
        if(VERBOSE >= TSP_LOG_ERROR) {
            printf("Error: Unable to open file '%s'. Check if the file exists and is readable.\n", filepath);
        }
        return TSP_FILE_ERROR; 
    }

    // Read the file line by line
    while (fgets(line, sizeof(line), file)) {
        if (do_print) { printf("Read line: %s", line);}

        char* token = strtok(line, ": \n");
        //NAME 
        if (!strcmp(token, "NAME")) {
            token = strtok(NULL, ": \n");
            if (do_print) { printf("Problem Name: %s\n", token);}
            /*if (strcmp(token, problem_name)) {
                if (VERBOSE >= 5) { printf("Error: Problem name in file '%s' does not match expected name '%s'.\n", token, problem_name);}
                out_code = TSP_INVALID_FORMAT;
                break;
            }*/
        }

        //TYPE
        else if (!strcmp(token, "TYPE")) {
            token = strtok(NULL, ": \n");
            if (do_print) { printf("Problem Type: %s\n", token);}
            if (strcmp(token, "TOUR")) {
                if (VERBOSE >= TSP_LOG_ERROR) { printf("Error: Unsupported solution type '%s'. Only 'TOUR' is supported.\n", token);}
                out_code = TSP_TYPE_NOT_SUPPORTED;
                break;
            }
        }

        //COMMENT
        else if (!strcmp(token, "COMMENT")) {
            token = strtok(NULL, ":\n");
            if (do_print) { printf("Comment: %s\n", token);}
        }

        //DIMENSION
        else if (!strcmp(token, "DIMENSION")) {
            token = strtok(NULL, ": \n");
            solution->n_vertex = atoi(token);
            if (do_print) { printf("Dimension: %d\n", solution->n_vertex);}
        }

        //TOUR_SECTION
        else if (!strcmp(token, "TOUR_SECTION")) {
            //done headers parsing
            if (do_print) { printf("Start reading tour...\n");}
            break;
        }

        else {
            out_code = TSP_INVALID_FORMAT;
            if (VERBOSE >= TSP_LOG_ERROR) { printf("Error: Unrecognized line format: '%s'. Expected headers like 'NAME', 'TYPE', 'DIMENSION', etc.\n", line);}
        }     
        
    }

    if(out_code == TSP_OK){
        //allocate memory for the tour
        int* tour = (int*)malloc(solution->n_vertex * sizeof(int));
        
        if(tour){
            //read the tour
            for(int i=0; i<solution->n_vertex; i++){
                char line_copy[512] = {0};
                if(fgets(line_copy, sizeof(line_copy), file) == NULL){ 
                    if(VERBOSE >= TSP_LOG_ERROR) {printf("Error: Unexpected end of file while reading tour.\n");} 
                    out_code = TSP_INVALID_FORMAT; break;
                }
                strcpy(line, line_copy); // preserve original line for error messages

                char* token = strtok(line, " \n");
 
                if(!token){
                    if(VERBOSE >= TSP_LOG_ERROR) {printf("Error: Invalid tour format for line %d. Expected 'vertex'. Got '%s'.\n",i, line_copy);}
                    out_code = TSP_INVALID_FORMAT; break;
                }

                tour[i] = atoi(token)-1; // TSPLIB95 indices start at 1, we convert to 0-based indexing

                if(do_print) { printf("Read tour #%d: %d\n", i, tour[i]+1);}
            }

            char * ress = fgets(line, sizeof(line), file); // read the "-1" line
            if((ress == NULL || strcmp(line, "-1\n")) && out_code == TSP_OK){
                if(VERBOSE >= TSP_LOG_ERROR) {printf("Error: Expected '-1' at the end of the tour section, but got '%s'.\n", line);}
                out_code = TSP_INVALID_FORMAT;
            }
           
        }
        else{
            if(VERBOSE >= TSP_LOG_ERROR) {printf("Error: Memory allocation failed for tour array.\n");}
            out_code = TSP_MEMORY_CORRUPTION;
        }

        if(out_code == TSP_OK){
            solution->tour = tour;
        }
        else{
            free(tour);
            tour = NULL;
        }
    }

    //calculate the cost of the tour
    if(out_code == TSP_OK){
        double cost = 0.0;
        for(int i=0; i<solution->n_vertex; i++){
            int curr = solution->tour[i];
            int next = solution->tour[(i + 1) % solution->n_vertex];
            cost += dist(curr,next, instance);
        }
        solution->cost = cost;
        if(do_print) { printf("Calculated tour cost: %lf\n", solution->cost);}
    }

    if(DEBUG >= TSP_DEBUG_ESSENTIAL && out_code == TSP_OK){
        //final consistency check
        if(solution->n_vertex != instance->n_vertex){
            if(VERBOSE >= TSP_LOG_ERROR) {printf("Error: Solution dimension (%d) does not match instance dimension (%d).\n", solution->n_vertex, instance->n_vertex);}
            out_code = TSP_INVALID_FORMAT;
        }

        for(int i=0; i<solution->n_vertex; i++){
            int idx = solution->tour[i];
            if(idx < 0 || idx >= instance->n_vertex){
                if(VERBOSE >= TSP_LOG_ERROR) {printf("Error: Tour vertex index out of bounds at position %d. Got %d, but expected between 0 and %d.\n", i, idx, instance->n_vertex - 1);}
                out_code = TSP_INVALID_FORMAT;
                break;
            }
        }

        int res_check = is_solution_feasible(instance, solution);
        if(do_print) {
            printf("__int Load solution check tour res: %s\n", tsp_strerr(res_check));
        }

        out_code = res_check;
    }


    fclose(file);
    return out_code;
}



int load_tsp_instance_solution(tsp_instance_t* instance, tsp_solution_t* solution, const char* problem_name){

    int res_ist = load_tsp_instance(instance, problem_name);
    if(res_ist != TSP_OK){
        if(VERBOSE >= 5) {printf("Error loading TSP instance: %s\n", tsp_strerr(res_ist));}
        return res_ist;
    }
    int res_sol = __int_load_tsp_solution(instance, solution, problem_name);
    if(res_sol != TSP_OK){
        if(VERBOSE >= 5) {
            printf("Error loading TSP solution: %s\n", tsp_strerr(res_sol));
            if(res_sol == TSP_FILE_ERROR){
                printf("Maybe the solution file is missing? Expected at: %s%s%s\n", TSP_DATA_FOLDER, problem_name, TSP_SOLUTION_SUFFIX);
            }
        }
        free_tsp_instance(instance);
        return res_sol;
    }
    return TSP_OK;
}

void free_tsp_instance(tsp_instance_t* instance){
    if(instance){
        free(instance->points);
        instance->points = NULL;
        instance->n_vertex = 0;
        instance->timelimit_sec = -1;
    }
}

void free_tsp_solution(tsp_solution_t* solution){
    if(solution){
        free(solution->tour);
        solution->tour = NULL;
        solution->n_vertex = 0;
        solution->cost = -1.0;
    }
}



#include <stdio.h>
#include <stdlib.h>
#include <assert.h>

// Pass the open pipe into the function!
void plot_tsp_solution(const tsp_instance_t *inst, const tsp_solution_t *sol) {
    // 1. Safety check on pointers

    FILE *gnuplotPipe = popen("gnuplot -persist", "w");
    if (!gnuplotPipe) {
        assert(0 && "Error: Unable to open Gnuplot.\n");
    }
    if (!inst || !sol || !inst->points || !sol->tour) {
        assert(0 && "Invalid input to plot_tsp_solution");
        return;
    }

    // 2. Write the tour to a temporary file (CRITICAL FOR ZOOMING)
    FILE *tempData = fopen("tsp_tour.tmp", "w");
    if (!tempData) {
        perror("Error: Unable to open temporary data file.");
        return;
    }

    // Send points in the order specified by the 'tour' array
    for (int i = 0; i < sol->n_vertex; i++) {
        int idx = sol->tour[i];
        fprintf(tempData, "%lf %lf\n", inst->points[idx].x, inst->points[idx].y);
    }

    // Close the loop by returning to the starting vertex
    int first_idx = sol->tour[0];
    fprintf(tempData, "%lf %lf\n", inst->points[first_idx].x, inst->points[first_idx].y);
    
    // Close the file so Gnuplot can read it safely
    fclose(tempData); 

    // 3. Send configuration commands to Gnuplot
    fprintf(gnuplotPipe, "set title 'TSP Solution - Cost: %.2f'\n", sol->cost);
    fprintf(gnuplotPipe, "set xlabel 'X Coordinate'\n");
    fprintf(gnuplotPipe, "set ylabel 'Y Coordinate'\n");
    fprintf(gnuplotPipe, "set grid\n");
    fprintf(gnuplotPipe, "set style line 1 lc rgb 'blue' pt 7 ps 1.5 lw 2\n");

    // 4. Plot from the FILE, not the stream. 
    fprintf(gnuplotPipe, "plot 'tsp_tour.tmp' with linespoints ls 1 title 'Tour'\n");

    // 5. Force the commands through the pipe
    fflush(gnuplotPipe);
    //getchar(); // Wait for user input before closing the plot

    // 6. Clean up
    pclose(gnuplotPipe);
    remove("tsp_tour.tmp"); // Delete the temporary file
}

//computes euclidian distance for points in R^2 (with rounding to the nearest integer as specified by TSPLIB95)
//this is slow
//this will be the bottle neck
//maybe use a matrix of distances to speed up
// _cost[i*n+j] will be the cost of the arc i->j
double euclidian_distance(vertex_t a, vertex_t b){
    return (int)(sqrt((a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y))+0.5)+0.0;
} 

double dist(int a, int b, tsp_instance_t* instance){
    if(instance->_distances==NULL){
        return euclidian_distance(instance->points[a], instance->points[b]);
    }
    else{
        return instance->_distances[a*instance->n_vertex+b];

    }
    
}

double compute_cost_tour(tsp_instance_t* instance, tsp_solution_t* solution){
    double real_cost = 0;
    int n = solution->n_vertex;

    for(int i=0 ; i< n; i++){
        int curr = solution->tour[i];

        // compute the cost of the arc curr->next
        int next = solution->tour[(i + 1) % n];
        real_cost += dist(curr, next, instance);
    }
    return real_cost;
}

//maybe add a way to stop to some errors
int is_solution_feasible(tsp_instance_t* instance, tsp_solution_t* solution){
    
    int n = solution->n_vertex;
    int out_code = TSP_OK;

    if (solution->n_vertex != instance->n_vertex) return TSP_NOT_A_TOUR; //consitency check

    int* visited =malloc(instance->n_vertex * sizeof(int));
    if(visited==NULL){
        return TSP_MEMORY_CORRUPTION; //exits immediately otherwise if visited is null memset will cause a segmentation fault
        
    }
    
    memset(visited, 0, instance->n_vertex * sizeof(int));
    
    for(int i=0 ; i< n && out_code==TSP_OK; i++){
        int curr = solution->tour[i];
        
        // checks whether the index is valid to avoid going out of bounds
        if (curr < 0 || curr >= n) out_code =TSP_MEMORY_CORRUPTION;

        // we label the node as visited
        visited[curr]++;
        if (visited[curr] > 1) out_code =TSP_NOT_A_TOUR; //early exit (if it's the second time i visit a node then the solution is not valid)
      
    }

    if(fabs(compute_cost_tour(instance,solution) - solution->cost) > EPSILON && out_code==TSP_OK){ // the values are close enough, and we have to check
        out_code = TSP_TOUR_COST_MISMATCH;
    }

    for(int i=0 ; i< n && out_code==TSP_OK; i++){
        if(visited[i]!=1) out_code= TSP_NOT_A_TOUR;
    }

    free(visited);
    visited = NULL;
    return out_code;
}

double* compute_distances_matrix(tsp_instance_t* instance){
    int n = instance->n_vertex;
    instance->_distances=(double*)malloc(n * n * sizeof(double));
    if(instance->_distances){
        for(int i =0; i<n; i++){
            for(int j=0; j<=i; j++){
                if(i==j) instance->_distances[i*n+j] = 0;
                else{
                    double d = euclidian_distance(instance->points[i], instance->points[j]); //since we have a simmetric matrix
                    instance->_distances[i*n+j]=d;
                    instance->_distances[j*n+i]=d; 
                }
            }
        }
    }

    return instance->_distances;
}

tsp_instance_t* generate_random_instance(int n_nodes, int board_size, unsigned int seed, double tl){
    srand(seed);
    tsp_instance_t* instance= (tsp_instance_t*) malloc(sizeof(tsp_instance_t));

    if(instance){
        instance->timelimit_sec = tl;
        instance->n_vertex = n_nodes;
        instance->_distances = NULL;
        instance->points = (vertex_t*) malloc(n_nodes * sizeof(vertex_t));
        if(instance->points){
            for(int i =0;i<n_nodes; i++){
                instance->points[i].x = (double) rand()/ RAND_MAX * board_size;
                instance->points[i].y = (double) rand()/ RAND_MAX * board_size;
            }
        }
        else{
            free(instance); //handles fail on memory allocation for points
            return NULL;
        }
    }

    return instance;
} //when you use the function you have to manually check if the allocations were successful (instance!=NULL)

//greedy construction of nearest neighbor
tsp_solution_t* nearest_neighbor_heuristic(tsp_instance_t* instance){
    int n = instance->n_vertex;
    tsp_solution_t* solution = (tsp_solution_t*) malloc(sizeof(tsp_solution_t));
    int * visited = malloc(n * sizeof(int));
    int i=0;
    int counter = 1;
    
    if (!solution || !visited) { //if the allocation was not successful
        if (solution) free(solution);
        if (visited) free(visited);
        return NULL;
    }
  
    memset(visited, 0, n * sizeof(int));
    solution->n_vertex = n;
    solution->tour = (int*) malloc(n * sizeof(int));
    solution->cost = 0;
    if(!solution->tour){
        free(solution);
        free(visited);
        visited = NULL;
        solution = NULL;
        return NULL;
    } //checks correct allocation of tour

    if(!instance->_distances){
        compute_distances_matrix(instance); //since we have to visit the whole matrix it's useful to having it computed
    }

    visited[0] = 1; //starting node is visited
    solution->tour[0] = 0;


    while(counter<n){ //until i have visited all nodes
        double min = PLUS_INF;
        int min_idx = 1;
        for(int j=0; j<n; j++){
            if(i!=j && min > instance->_distances[i*n+j] && !visited[j]){ //i can only visit unvisited nodes
                min = instance->_distances[i*n+j];
                min_idx = j;
            }
        }
        visited[min_idx] = 1;
        solution->tour[counter] = min_idx;
        solution->cost += min;
        i = min_idx; //next iteration we will look for i's nearest neighbor
        counter++;
    }
    solution->cost+= instance->_distances[solution->tour[n-1]*n + solution->tour[0]];
       
    free(visited); //avoid memory leaks
    visited =NULL; 
    return solution;
}
