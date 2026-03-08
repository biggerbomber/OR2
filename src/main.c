#include <stdio.h>
#include "tsp.h"

void test_plotting();
void test_check_tour();
void test_generate_random_instance();
void test_nearest_neighbor_heuristic();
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
        //testing the generate_random_instances
        //test_generate_random_instance();
        //testing the nearest neighbour heuristic
        test_nearest_neighbor_heuristic();

        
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

void test_generate_random_instance() {
    printf("--- START TEST: generate_random_instance ---\n");

    // Test parameters
    int test_nodes = 5;
    int test_board_size = 1000;
    unsigned int test_seed = 12345;
    double test_tl = 3600.0;

    // Function call
    tsp_instance_t* inst = generate_random_instance(test_nodes, test_board_size, test_seed, test_tl);

    // 1. Allocation Check
    if (inst == NULL) {
        printf(" TEST FAILED: Returned instance is NULL (allocation error).\n");
        return; // Stop the test to avoid a Segmentation Fault
    }
    printf(" Instance struct allocation: OK\n");

    // 2. Variable Assignment Check
    if (inst->n_vertex == test_nodes && inst->timelimit_sec == test_tl) {
        printf(" Basic parameters (n_vertex, timelimit): OK\n");
    } else {
        printf(" TEST FAILED: Wrong basic parameters. Found nodes=%d, tl=%f\n", inst->n_vertex, inst->timelimit_sec);
    }

    if (inst->_distances == NULL) {
        printf(" _distances initialized to NULL: OK\n");
    } else {
        printf(" TEST FAILED: _distances is not NULL.\n");
    }

    // 3. Points and Spatial Range Check
    if (inst->points != NULL) {
        printf(" Points array allocation: OK\n");
        printf("   Generated coordinates:\n");
        
        int range_ok = 1;
        for (int i = 0; i < inst->n_vertex; i++) {
            printf("   - Node %d: x = %8.2f, y = %8.2f\n", i, inst->points[i].x, inst->points[i].y);
            
            // Verify they don't exceed the board size or drop below zero
            if (inst->points[i].x < 0 || inst->points[i].x > test_board_size ||
                inst->points[i].y < 0 || inst->points[i].y > test_board_size) {
                range_ok = 0;
            }
        }
        
        if (range_ok) {
            printf(" Coordinates range [0, %d]: OK\n", test_board_size);
        } else {
            printf(" TEST FAILED: Some coordinates are out of the allowed range!\n");
        }
    } else {
        printf(" TEST FAILED: The points array is NULL.\n");
    }

    // 4. Memory Cleanup (Test clean-up)
    free(inst->points);
    free(inst);
    printf(" Test memory cleanup: OK\n");

    printf("--- END TEST ---\n\n");
}

void test_nearest_neighbor_heuristic() {
    printf("--- START TEST: nearest_neighbor_heuristic ---\n");

    int n_nodes = 6;
    int board_size = 100;
    unsigned int seed = 42; // Fixed seed for reproducible tests
    
    // 1. Setup: Generate instance
    tsp_instance_t* inst = generate_random_instance(n_nodes, board_size, seed, 3600.0);
    if (!inst) {
        printf(" TEST FAILED: Could not generate instance.\n");
        return;
    }

    // 2. Execution: Run the heuristic
    tsp_solution_t* sol = nearest_neighbor_heuristic(inst);

    if (!sol || !sol->tour) {
        printf(" TEST FAILED: Heuristic returned NULL or tour is NULL.\n");
        // Cleanup instance before exiting
        if (inst->points) free(inst->points);
        if (inst->_distances) free(inst->_distances);
        free(inst);
        return;
    }
    printf(" Heuristic execution: OK\n");

    // 3. Validation: Print the tour and check for duplicates/misses
    printf("   Generated Tour: ");
    int* visit_counts = (int*) calloc(n_nodes, sizeof(int));
    int is_valid_tour = 1;
    
    for (int i = 0; i < n_nodes; i++) {
        int city = sol->tour[i];
        printf("%d ", city);
        
        if (city < 0 || city >= n_nodes) {
            is_valid_tour = 0; // City ID out of bounds
        } else {
            visit_counts[city]++;
        }
    }
    printf("-> %d (Return)\n", sol->tour[0]);

    for (int i = 0; i < n_nodes; i++) {
        if (visit_counts[i] != 1) is_valid_tour = 0;
    }
    free(visit_counts);

    if (is_valid_tour) {
        printf(" Tour validity (all cities visited exactly once): OK\n");
    } else {
        printf(" TEST FAILED: Tour is invalid (missed or duplicated cities)!\n");
    }

    // 4. Validation: Verify the cost calculation
    double manual_cost = 0.0;
    for (int i = 0; i < n_nodes - 1; i++) {
        int from = sol->tour[i];
        int to = sol->tour[i+1];
        manual_cost += inst->_distances[from * n_nodes + to];
    }
    // Add return trip
    manual_cost += inst->_distances[sol->tour[n_nodes - 1] * n_nodes + sol->tour[0]];

    printf("   Algorithm Cost: %.2f\n", sol->cost);
    printf("   Manual Cost:    %.2f\n", manual_cost);
    
    // Using a small epsilon for double comparison just in case
    if (sol->cost >= manual_cost - 0.01 && sol->cost <= manual_cost + 0.01) {
        printf(" Cost calculation accuracy: OK\n");
    } else {
        printf(" TEST FAILED: Algorithm cost does not match manual recalculation.\n");
    }

    // 5. Cleanup memory
    free(sol->tour);
    free(sol);
    free(inst->points);
    free(inst->_distances);
    free(inst);
    
    printf(" Memory cleanup: OK\n");
    printf("--- END TEST ---\n\n");
}