#include <stdio.h>
#include "tsp.h"


void parse_command_line(int argc, char** argv, tsp_instance_t *inst, char* file_name);

void test_init_in_extra_mileage(int n){

    tsp_log(TSP_LOG_INFO, "Starting test_init_in_extra_mileage...\n");
    
    double cost;
    int counter = 0;
    tsp_instance_t instance;

    for(int i =0; i<100; i++){
        init_instance(&instance, TSP_IMPL_PERMUTATION);
        instance.n_vertex = n;
        instance.seed = rand();

        generate_random_instance(&instance);
        compute_distances_matrix(&instance);

        extra_mileage_heuristic(&instance, TSP_LONGEST_EDGE); //is the init actually better?
        check_optimal_tour(&instance);

        cost = instance.optimal_solution.cost;

        extra_mileage_heuristic(&instance, TSP_CONVEX_HULL); 
        check_optimal_tour(&instance);

        if(cost>instance.optimal_solution.cost){ //better solution is found
            counter++;
            tsp_log(TSP_LOG_RESULTS, "Convex hull is Better! [%i]\n", i);
        }
        else{
            tsp_log(TSP_LOG_RESULTS, "Longest edge is Better! [%i]\n", i);
        }


        free_tsp_instance(&instance);
    }

    tsp_log(TSP_LOG_RESULTS, "Convex hull is better than longest edge in %i %% of the times\n", counter);
}

void test_compare_heuristics(int n, double total_time_limit) {
    tsp_log(TSP_LOG_INFO, "Starting benchmark: NN+2opt vs EM+2opt (%d nodes, 100 iterations)...\n", n);

    srand(time(NULL));

    int wins_nn = 0;
    int wins_em = 0;
    int ties = 0;

    for (int i = 0; i < 100; i++) {
        int current_seed = rand(); 
        
        double cost_nn = 0.0;
        double cost_em = 0.0;

        // ==============================================================
        // CHALLENGER 1: Nearest Neighbor + 2-Opt
        // ==============================================================
        tsp_instance_t inst_nn;
        init_instance(&inst_nn, TSP_IMPL_PERMUTATION);
        inst_nn.n_vertex = n;
        inst_nn.seed = current_seed; // assign the seed
        inst_nn.generate_randomly = 1;
        inst_nn.fraction_time_for_greedy_sol = 0.5;

        generate_random_instance(&inst_nn);
        compute_distances_matrix(&inst_nn);

        // Timer for construction (NN)
        inst_nn.timelimit_sec = total_time_limit * inst_nn.fraction_time_for_greedy_sol;
        start_timer(&inst_nn);
        nearest_neighbor_heuristic(&inst_nn);

        // Timer for refinement (2-Opt)
        inst_nn.timelimit_sec = total_time_limit * (1.0 - inst_nn.fraction_time_for_greedy_sol);
        reset_timer(&inst_nn);
        start_timer(&inst_nn);
        refining_heuristic_2opt(&inst_nn);

        check_optimal_tour(&inst_nn);
        cost_nn = inst_nn.optimal_solution.cost;
        
        free_tsp_instance(&inst_nn); // clean up instance 1

        // ==============================================================
        // CHALLENGER 2: Extra Mileage + 2-Opt
        // ==============================================================
        tsp_instance_t inst_em;
        init_instance(&inst_em, TSP_IMPL_SUCCESSOR);
        inst_em.n_vertex = n;
        inst_em.seed = current_seed; // same seed: same instance!
        inst_em.generate_randomly = 1;
        inst_em.fraction_time_for_greedy_sol = 0.5;

        generate_random_instance(&inst_em);
        compute_distances_matrix(&inst_em);

        // Timer for construction (EM)
        inst_em.timelimit_sec = total_time_limit * inst_em.fraction_time_for_greedy_sol;
        start_timer(&inst_em);
        inst_em.optimal_solution.type = TSP_IMPL_SUCCESSOR; // force successors
        extra_mileage_heuristic(&inst_em, TSP_CONVEX_HULL);

        // Timer for refinement (2-Opt)
        inst_em.timelimit_sec = total_time_limit * (1.0 - inst_em.fraction_time_for_greedy_sol);
        reset_timer(&inst_em);
        start_timer(&inst_em);
        refining_heuristic_2opt(&inst_em);

        check_optimal_tour(&inst_em);
        cost_em = inst_em.optimal_solution.cost;
        
        free_tsp_instance(&inst_em); // Clean up instance 2

        // ==============================================================
        // WINNER:  
        // ==============================================================
        if (cost_nn < cost_em - EPSILON) {
            wins_nn++;
            tsp_log(TSP_LOG_INFO, "[Iter %3d] Winner: NN (NN: %.2f | EM: %.2f)\n", i+1, cost_nn, cost_em);
        } else if (cost_em < cost_nn - EPSILON) {
            wins_em++;
            tsp_log(TSP_LOG_INFO, "[Iter %3d] Winner: EM (NN: %.2f | EM: %.2f)\n", i+1, cost_nn, cost_em);
        } else {
            ties++;
            tsp_log(TSP_LOG_INFO, "[Iter %3d] Tie! (Cost: %.2f)\n", i+1, cost_nn);
        }
    }

    // ==============================================================
    // PRINT GLOBAL RESULTS
    // ==============================================================
    tsp_log(TSP_LOG_RESULTS, "\n==========================================\n");
    tsp_log(TSP_LOG_RESULTS, " Benchmark Results on 100 instances (%d nodi)\n", n);
    tsp_log(TSP_LOG_RESULTS, "==========================================\n");
    tsp_log(TSP_LOG_RESULTS, "Wins NN + 2-opt : %d%%\n", wins_nn);
    tsp_log(TSP_LOG_RESULTS, "Wins EM + 2-opt : %d%%\n", wins_em);
    tsp_log(TSP_LOG_RESULTS, "Ties             : %d%%\n", ties);
    tsp_log(TSP_LOG_RESULTS, "==========================================\n\n");
}

int main(int argc, char **argv) {

//thanks casucci
#ifdef _WIN32
    setup_windows_console();
#endif
    tsp_instance_t instance;
    init_instance(&instance, TSP_IMPL_PERMUTATION);
    
    char file_name [100] = {0};

    parse_command_line(argc, argv, &instance, file_name);

    init_plot(&instance, TSP_PLOT_INTERACTIVE);

    //test_compare_heuristics(instance.n_vertex, instance.timelimit_sec);

    
    //loading istance
    if(instance.generate_randomly){
        tsp_log(TSP_LOG_INFO, "Generating random instance with %d vertices and seed %d...\n", instance.n_vertex, instance.seed);
        generate_random_instance(&instance);
    } else {
        tsp_log(TSP_LOG_INFO, "Loading instance from file '%s'...\n", file_name);
        load_tsp_instance(&instance, file_name);
    }

    //compute distances
    if(IS_DISTANCES_ENABLED){
        compute_distances_matrix(&instance);
    }


    double total_time_limit = instance.timelimit_sec;
    instance.timelimit_sec = total_time_limit * instance.fraction_time_for_greedy_sol; // set the time limit for the greedy solution, as a fraction of the total time limit
    start_timer(&instance); 

    //constructive euristic
    switch (instance.greedy_sol_type)
    {
    case TSP_NEAREST_NEIGHBOR:
        nearest_neighbor_heuristic(&instance);
        break;
    case TSP_EXTRA_MILEAGE:

        instance.optimal_solution.type  = TSP_IMPL_SUCCESSOR;

        extra_mileage_heuristic(&instance, TSP_LONGEST_EDGE);
        break;
    default:
        tsp_die(TSP_DEBUG_BASIC, 1, "Invalid greedy solution type specified in instance\n");
        break;
    }

    check_optimal_tour(&instance);

    instance.timelimit_sec = total_time_limit * (1 - instance.fraction_time_for_greedy_sol); 
    reset_timer(&instance); 
    start_timer(&instance); // restart timer for the refining heuristic

    //refining heuristic
    switch (instance.refining_sol_type)
    {
    case TSP_NO_REFINING:
        tsp_log(TSP_LOG_INFO, "No refining heuristic will be applied...\n");
        break;
    case TSP_2OPT:
        refining_heuristic_2opt(&instance);
        break;
    default:
        tsp_die(TSP_DEBUG_BASIC, 1, "Invalid refining solution type specified in instance\n");
        break;
    }

    check_optimal_tour(&instance);

    free_tsp_instance(&instance);
    
    return 0;


/*
    if(DEBUG>=__TSP_NO_DEBUG){ //EARLY DEBUG ONLY TEST METHODS

        start_timer(&instance);
        
        if(strlen(file_name)>0){
            tsp_log(TSP_LOG_INFO, "Loading instance and solution from file '%s'...\n", file_name);
            load_tsp_instance(&instance, file_name);
        } else {
            tsp_log(TSP_LOG_INFO, "Generating random instance with %d vertices and seed %d...\n", instance.n_vertex, instance.seed);
            generate_random_instance(&instance);
        }

        init_plot(&instance, TSP_PLOT_INTERACTIVE);

        compute_distances_matrix(&instance);
        //nearest_neighbor_heuristic(&instance);
        //check_optimal_tour(&instance);
        //plot_tsp_optimal_solution(&instance);

        test_init_in_extra_mileage(instance.n_vertex);
        nearest_neighbor_heuristic(&instance);
        //extra_mileage_heuristic(&instance);
        start_timer(&instance); //restart timer before the local search, so the time limit is not affected by the construction phase
        instance.timelimit_sec = 40; // set a time limit for the local search, so it does not run indefinitely on large instances. This is just for testing purposes, it can be set from command line with -tl or -time_limit
        refining_heuristic_2opt(&instance);
        check_optimal_tour(&instance);

        free_tsp_instance(&instance);
    }
    return 0;*/


}

void parse_command_line(int argc, char** argv, tsp_instance_t *inst, char* file_name) 
{ 
	for(int i=0; i<argc; i++){
        tsp_log(TSP_LOG_INFO,"argv[%d]: %s\n", i, argv[i]);
    }
  
    int load_from_file = 0;
    int generate_random = 0;   
    int do_refining = 0;

    int help = 0; if ( argc < 1 ) help = 1;	

	for ( int i = 1; i < argc; i++ ) 
	{ 
		if ( strcmp(argv[i],"-file") == 0 ) { strcpy(file_name, argv[++i]); load_from_file = 1; continue; } 	            // input file
		if ( strcmp(argv[i],"-input") == 0 ) { strcpy(file_name, argv[++i]); load_from_file = 1; continue; } 			    // input file
		if ( strcmp(argv[i],"-f") == 0 ) { strcpy(file_name, argv[++i]); load_from_file = 1; continue; } 				    // input file
		if ( strcmp(argv[i],"-time_limit") == 0 ) { inst->timelimit_sec = atof(argv[++i]); continue; }	                    // total time limit (in seconds)
        if ( strcmp(argv[i],"-tl") == 0 ) { inst->timelimit_sec= atof(argv[++i]) ; continue; }                              // total time limit (in seconds)
        if ( strcmp(argv[i],"-n") == 0 ) {  inst->n_vertex = atoi(argv[++i]); generate_random = 1;continue; } 				// generate random instance
        if( strcmp(argv[i],"-seed") == 0 ) {  inst->seed = atoi(argv[++i]); continue; } 
        if ( strcmp(argv[i],"-2opt") == 0 ) {inst->refining_sol_type = TSP_2OPT; do_refining = 1; continue; }	
        if( strcmp(argv[i], "-gen_time") == 0 ) { inst->fraction_time_for_greedy_sol = atof(argv[++i]); continue; }
        if( strcmp(argv[i], "-cnstr") == 0 ) { inst->greedy_sol_type = parse_greedy_sol_type(argv[++i]); continue; }
		if ( strcmp(argv[i],"-help") == 0 ) { help = 1; continue; } 									                    // help
		if ( strcmp(argv[i],"--help") == 0 ) { help = 1; continue; } 									                    // help
		help = 1;
    }      

    
	if ( help || (VERBOSE >= TSP_LOG_INFO) )		// print current parameters
	{
		printf("\n\navailable parameters (vers. 03-mar-2026) --------------------------------------------------\n\n");
		printf("-file|-input|-f %s\n", !strcmp(file_name,"") ? file_name : "none"); 
		printf("-time_limit|-tl %lf\n", inst->timelimit_sec ); 
        printf("-n %d\n", inst->n_vertex);
        printf("-seed %d\n", inst->seed); 
        printf("-gen_time %lf\n", inst->fraction_time_for_greedy_sol);
        printf("-cnstr %s\n", inst->greedy_sol_type == TSP_NEAREST_NEIGHBOR ? "nn" : "em");
        printf("-refinement %s\n", inst->refining_sol_type == TSP_2OPT ? "2opt" : "none");
		printf("\nenter -help or --help for help\n");
		printf("----------------------------------------------------------------------------------------------\n\n");
	}    

    tsp_die(__TSP_NO_DEBUG, !(load_from_file || generate_random), "No valid instance generator specified, either -file or -n must be specified\n");
    if(load_from_file)
    {
        inst->generate_randomly = 0;
        tsp_log(TSP_LOG_INFO, "Instance will be loaded from file '%s'\n", file_name);
    }else if(generate_random)
    {
        inst->generate_randomly = 1;
        tsp_log(TSP_LOG_INFO, "Instance will be generated randomly with %d vertices and seed %d\n", inst->n_vertex, inst->seed);
    }

    if(do_refining && inst->fraction_time_for_greedy_sol >= 1 - EPSILON){
        inst->fraction_time_for_greedy_sol = 0.5; //default 50%
        tsp_log(TSP_LOG_WARNING, "Warning: Refining heuristic specified but fraction of time for greedy solution is set to 1 or more. Setting fraction of time for greedy solution to 0.5\n");
    }
	
	if ( help ) {
        printf("Skill issue!!! :)\n");
        tsp_die(__TSP_NO_DEBUG,1,"Exiting... wrong parameters\n");
    }

}  
