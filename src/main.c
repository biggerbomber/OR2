#include <stdio.h>
#include "tsp.h"

void test_plotting();
void test_check_tour();
void parse_command_line(int argc, char** argv, tsp_instance_t *inst, char* file_name); 

int main(int argc, char **argv) {
    tsp_instance_t instance = {0};
    tsp_solution_t solution = {0};
    char file_name [100] = {0};

    parse_command_line(argc, argv, &instance, file_name);
    if(DEBUG>=TSP_DEBUG_PEDANTIC){ //EARLY DEBUG ONLY TEST METHODS

        //testing the plotting by genertion a circle of points and a tour that goes through them in order
        //test_plotting();
        //testing the check_tour function by exploring its possible behaviour
        //test_check_tour();

        
        load_tsp_instance_solution(&instance, &solution, file_name);
        compute_distances_matrix(&instance);
        printf("check_tour output: %s\n", tsp_strerr(is_solution_feasible(&instance, &solution)));
        plot_tsp_solution(&instance, &solution);
        free_tsp_instance(&instance);
        free_tsp_solution(&solution);


    }
    return 0;
}

void parse_command_line(int argc, char** argv, tsp_instance_t *inst, char* file_name) 
{ 
	
	if ( VERBOSE >= TSP_LOG_INFO ) printf(" running %s with %d parameters \n", argv[0], argc-1); 
		
	// default   
	inst->n_vertex=0;
    inst->points=NULL;
    inst->timelimit_sec=STD_TIMELIMIT;
    
    // max n. of branching nodes in the final run (-1 unlimited)        

    int help = 0; if ( argc < 1 ) help = 1;	
	for ( int i = 1; i < argc; i++ ) 
	{ 
		if ( strcmp(argv[i],"-file_name") == 0 ) { strcpy(file_name, argv[++i]); continue; } 	        // input file
		if ( strcmp(argv[i],"-input") == 0 ) { strcpy(file_name, argv[++i]); continue; } 			    // input file
		if ( strcmp(argv[i],"-f") == 0 ) { strcpy(file_name, argv[++i]); continue; } 				    // input file
		if ( strcmp(argv[i],"-time_limit") == 0 ) { inst->timelimit_sec = atof(argv[++i]); continue; }	// total time limit (in seconds)
        if ( strcmp(argv[i],"--tl") == 0 ) { inst->timelimit_sec= atof(argv[++i]) ; continue; }         //
		if ( strcmp(argv[i],"-help") == 0 ) { help = 1; continue; } 									// help
		if ( strcmp(argv[i],"--help") == 0 ) { help = 1; continue; } 									// help
		help = 1;
    }      

	if ( help || (VERBOSE >= TSP_LOG_INFO) )		// print current parameters
	{
		printf("\n\navailable parameters (vers. 03-mar-2026) --------------------------------------------------\n");
		printf("-file %s\n", file_name); 
		printf("-time_limit %lf\n", inst->timelimit_sec);  
		printf("\nenter -help or --help for help\n");
		printf("----------------------------------------------------------------------------------------------\n\n");
	}        
	
	if ( help ) {
        printf("Skill issue!!! :)\n");
        exit(1);
    }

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

void test_check_tour() {
    printf("--- Start Test: check_tour ---\n");

    // 1. Instance setup: 4 points forming a square with side length 1
    // P0(0,0), P1(1,0), P2(1,1), P3(0,1)
    tsp_instance_t inst;
    inst.n_vertex = 4;
    inst.points = (vertex_t*)malloc(inst.n_vertex * sizeof(vertex_t));
    inst.points[0] = (vertex_t){0.0, 0.0};
    inst.points[1] = (vertex_t){1.0, 0.0};
    inst.points[2] = (vertex_t){1.0, 1.0};
    inst.points[3] = (vertex_t){0.0, 1.0};
    inst.timelimit_sec = -1;

    // 2. Solution setup
    tsp_solution_t sol;
    sol.n_vertex = 4;
    sol.tour = (int*)malloc(sol.n_vertex * sizeof(int));
    
    // --- CASE 1: Valid tour (0 -> 1 -> 2 -> 3 -> [0])
    // Expected cost: 1+1+1+1 = 4.0
    sol.tour[0] = 0; sol.tour[1] = 1; sol.tour[2] = 2; sol.tour[3] = 3;
    sol.cost = 4.0;
    if (is_solution_feasible(&inst, &sol) == TSP_OK) {
        printf("[OK] Test 1: Valid tour recognized.\n");
    } else {
        printf("[ERROR] Test 1: Valid tour rejected.\n");
    }
    printf("output: %s\n", tsp_strerr(is_solution_feasible(&inst, &sol)));

    // --- CASE 2: Incorrect cost
    sol.cost = 5.0; // Declaring a fake cost
    if (is_solution_feasible(&inst, &sol) == TSP_TOUR_COST_MISMATCH) {
        printf("[OK] Test 2: Incorrect cost detected correctly.\n");
    } else {
        printf("[ERROR] Test 2: Incorrect cost NOT detected.\n");
    }
    printf("output: %s\n", tsp_strerr(is_solution_feasible(&inst, &sol)));
    sol.cost = 4.0; // Reset to correct cost

    // --- CASE 3: Duplicated node (e.g., 0 -> 1 -> 2 -> 2)
    int original_node = sol.tour[3];
    sol.tour[3] = 2; 
    if (is_solution_feasible(&inst, &sol) == TSP_NOT_A_TOUR) {
        printf("[OK] Test 3: Duplicated node detected correctly.\n");
    } else {
        printf("[ERROR] Test 3: Duplicated node NOT detected.\n");
    }
    printf("output: %s\n", tsp_strerr(is_solution_feasible(&inst, &sol)));
    sol.tour[3] = original_node; // Reset

    // --- CASE 4: Index out of bounds (e.g., node 99)
    sol.tour[0] = 99;
    if (is_solution_feasible(&inst, &sol) == TSP_MEMORY_CORRUPTION) {
        printf("[OK] Test 4: Out of bounds index detected correctly.\n");
    } else {
        printf("[ERROR] Test 4: Out of bounds index NOT detected.\n");
    }
    printf("output: %s\n", tsp_strerr(is_solution_feasible(&inst, &sol)));

    // Clean up memory
    free(inst.points);
    free(sol.tour);
    printf("--- End Test ---\n");
}