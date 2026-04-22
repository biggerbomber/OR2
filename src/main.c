#include <stdio.h>
#include "tsp.h"


void parse_command_line(int argc, char** argv, tsp_instance_t *inst, char* file_name);

void test_exact(int argc, char** argv) {
    tsp_instance_t instance;
    init_instance(&instance);
    
    char file_name [100] = {0};
    parse_command_line(argc, argv, &instance, file_name);

    init_plot(&instance, TSP_PLOT_INTERACTIVE);

    // If loading from file, we also load the optimal solution for comparison
    tsp_solution_t known_sol;
    init_solution(&known_sol);
    int comparison_mode = 0;

    if(instance.generate_randomly){
        tsp_log(TSP_LOG_INFO, "Generating random instance with %d vertices and seed %d...\n", instance.n_vertex, instance.seed);
        generate_random_instance(&instance);
    } else {
        tsp_log(TSP_LOG_INFO, "Loading instance from file '%s'...\n", file_name);
        // load_tsp_instance is already called inside load_tsp_instance_solution
        // Or if we don't have a solution, we load it here.
        // Actually, let's just use load_tsp_instance_solution which does both if possible.
        
        tsp_log(TSP_LOG_INFO, "Attempting to load instance and known optimal solution for comparison...\n");
        load_tsp_instance_solution(&instance, &known_sol, file_name);
        comparison_mode = 1;
    }

    // Compute distances
    if(IS_DISTANCES_ENABLED){
        compute_distances_matrix(&instance);
    }

    start_timer(&instance); 

    // Solve using CPLEX
    tsp_log(TSP_LOG_INFO, "Solving TSP (2-matching relax.) using CPLEX exact solver...\n");
    TSPopt(&instance);

    // Plot and report
    plot_tsp_optimal_solution(&instance);
    
    tsp_log(TSP_LOG_RESULTS, "CPLEX solution found. Cost: %lf, Components: %d\n", 
            instance.optimal_solution.cost, 
            (int)ceil(instance.optimal_solution.cost / 1e15)); // This is dummy, build_sol logs the actual component count

    if (comparison_mode) {
        tsp_log(TSP_LOG_RESULTS, "--------------------------------------------------\n");
        tsp_log(TSP_LOG_RESULTS, "COMPARISON WITH TSPLIB OPTIMAL SOLUTION:\n");
        tsp_log(TSP_LOG_RESULTS, "TSPLIB Optimal Cost: %lf\n", known_sol.cost);
        tsp_log(TSP_LOG_RESULTS, "CPLEX (Relaxation) Cost: %lf\n", instance.optimal_solution.cost);
        tsp_log(TSP_LOG_RESULTS, "Gap: %lf%%\n", 100.0 * (known_sol.cost - instance.optimal_solution.cost) / known_sol.cost);
        tsp_log(TSP_LOG_RESULTS, "--------------------------------------------------\n");
        free_tsp_solution(&known_sol);
    }
    
    free_tsp_instance(&instance);
}

int run(int argc, char** argv) {

//thanks casucci
#ifdef _WIN32
    setup_windows_console();
#endif
    tsp_instance_t instance;
    init_instance(&instance);
    
    char file_name [100] = {0};

    parse_command_line(argc, argv, &instance, file_name);

    init_plot(&instance, TSP_PLOT_INTERACTIVE);

    //loading istance
    if(instance.generate_randomly){
        tsp_log(TSP_LOG_INFO, "Generating random instance with %d vertices and seed %d...\n", instance.n_vertex, instance.seed);
        generate_random_instance(&instance);
    } else {
        tsp_log(TSP_LOG_INFO, "Loading instance from file '%s'...\n", file_name);
        //load_tsp_instance(&instance, file_name);
        tsp_solution_t sol_opt;
        tsp_instance_t ist_opt;

        init_solution(&sol_opt);
        init_instance(&ist_opt);
        load_tsp_instance_solution(&ist_opt, &sol_opt, file_name);

        init_plot(&ist_opt, TSP_PLOT_STATIC);

        plot_tsp_solution(&ist_opt, &sol_opt);

        close_plot(&ist_opt);
        free_tsp_solution(&sol_opt);
        free_tsp_instance(&ist_opt);

        load_tsp_instance(&instance, file_name);

        /*
        plot_tsp_optimal_solution(&instance);
        close_plot(&instance);*/
        //return 0; // if the instance is loaded from file, we assume that the optimal solution is also loaded and we just plot it and exit
    }

    //compute distances
    if(IS_DISTANCES_ENABLED){
        compute_distances_matrix(&instance);
    }


    double total_time_limit = instance.timelimit_sec;
    instance.timelimit_sec = total_time_limit * instance.fraction_time_for_greedy_sol; // set the time limit for the greedy solution, as a fraction of the total time limit
    start_timer(&instance); 

    //call a driver function tsp_optimize
    tsp_solution_t solution;
    init_solution(&solution);
    solution.n_vertex = instance.n_vertex;
    //constructive heuristic
    switch (instance.greedy_sol_type)
    {
    case TSP_NEAREST_NEIGHBOR:
        nearest_neighbor_heuristic(&instance, &solution);
        break;
    case TSP_EXTRA_MILEAGE:
        extra_mileage_heuristic(&instance, &solution, TSP_CONVEX_HULL);
        break;
    case TSP_GRASP_NN:
        grasp_nearest_neighbor_heuristic(&instance, &solution, 2);
        copy_solution(&instance.optimal_solution, &solution);
        break;
    default:
        tsp_die(TSP_DEBUG_BASIC, 1, "Invalid greedy solution type specified in instance\n");
        break;
    }

    copy_solution(&instance.optimal_solution, &solution);
    check_optimal_tour(&instance);

    free_tsp_solution(&solution);

    instance.timelimit_sec = total_time_limit * (1 - instance.fraction_time_for_greedy_sol); 
    reset_timer(&instance); 
    start_timer(&instance); // restart timer for the refining heuristic


    tsp_solution_t candidate;
    init_solution(&candidate);

    candidate.tour = (int*)malloc(instance.n_vertex * sizeof(int));
    copy_solution(&candidate, &instance.optimal_solution);

    //refining heuristic
    switch (instance.refining_sol_type)
    {
    case TSP_NO_REFINING:
        tsp_log(TSP_LOG_INFO, "No refining heuristic will be applied...\n");
        break;
    case TSP_2OPT:
        tsp_log(TSP_LOG_INFO, "Refining solution with 2-opt heuristic...\n");
        refining_heuristic_2opt(&instance, &candidate);
        break;
    case TSP_VNS:
        vns(&instance,&candidate, 4000, 30, 100); // max_no_improv, max_no_improv_perturb, k_max
        break;
    case TSP_TABOO:
        taboo_search(&instance, &candidate, 0, 80, 0.5); // min_taboo_tenure, max_taboo_tenure, slope
        break;
    case TSP_GEN_ALG:
        refining_heuristic_2opt(&instance, &candidate);
        genetic_algorithm(&instance, &candidate, 100, 10000);
        break;
    default:
        tsp_die(TSP_DEBUG_BASIC, 1, "Invalid refining solution type specified in instance\n");
        break;
    }

    plot_tsp_optimal_solution(&instance);
    check_optimal_tour(&instance);

    free_tsp_solution(&candidate);
    free_tsp_instance(&instance);
    
    return 0;

}

int main(int argc, char **argv) {
    //debug
    setvbuf(stdout, NULL, _IONBF, 0);

    // check if we want to run the exact solver test
    int is_exact = 0;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-exact") == 0) {
            is_exact = 1;
            break;
        }
    }

    if (is_exact) {
        test_exact(argc, argv);
    } else {
        run(argc, argv);
    }
    
    return 0;
}

void parse_command_line(int argc, char** argv, tsp_instance_t *inst, char* file_name) 
{ 
	for(int i=0; i<argc; i++){
        tsp_log(TSP_LOG_INFO,"argv[%d]: %s\n", i, argv[i]);
    }
  
    int load_from_file = 0;
    int generate_random = 0;   
    int do_refining = 0;
    int is_exact = 0;

    int help = 0; if ( argc < 1 ) help = 1;	

	for ( int i = 1; i < argc; i++ ) 
	{ 
		if ( strcmp(argv[i],"-file") == 0 ) { strcpy(file_name, argv[++i]); load_from_file = 1; continue; } 	            // input file
		if ( strcmp(argv[i],"-input") == 0 ) { strcpy(file_name, argv[++i]); load_from_file = 1; continue; } 			    // input file
		if ( strcmp(argv[i],"-f") == 0 ) { strcpy(file_name, argv[++i]); load_from_file = 1; continue; } 				    // input file
		if ( strcmp(argv[i],"-time_limit") == 0 ) { inst->timelimit_sec = atof(argv[++i]); continue; }	                    // total time limit (in seconds)
        if ( strcmp(argv[i],"-tl") == 0 ) { inst->timelimit_sec= atof(argv[++i]) ; continue; }                              // total time limit (in seconds)
        if ( strcmp(argv[i],"-n") == 0 ) {  inst->n_vertex = atoi(argv[++i]); generate_random = 1;continue; } 				// generate random instance
        if ( strcmp(argv[i],"-seed") == 0 ) {  inst->seed = atoi(argv[++i]); continue; }                                    // setting the seed of the instance
        if ( strcmp(argv[i],"-ref") == 0 ) {inst->refining_sol_type = parse_refining_sol_type(argv[++i]); do_refining = 1; continue; }	            // is the solution refined by two opt?
        if ( strcmp(argv[i], "-gen_time") == 0 ) { inst->fraction_time_for_greedy_sol = atof(argv[++i]); continue; }        // what fraction of tl is given to generation time?
        if ( strcmp(argv[i], "-cnstr") == 0 ) { inst->greedy_sol_type = parse_greedy_sol_type(argv[++i]); continue; }       // what constructive heuristic should we use?
        if ( strcmp(argv[i],"-exact") == 0 ) { is_exact = 1; continue; }                                                   // exact solver
        if ( strcmp(argv[i],"-help") == 0 ) { help = 1; continue; } 									                    // help
		if ( strcmp(argv[i],"--help") == 0 ) { help = 1; continue; } 									                    // help
		
        printf("Other type of arguments: %s\n", argv[i]);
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
        printf("-exact %s\n", is_exact ? "yes" : "no");
		printf("\nenter -help or --help for help\n");
		printf("----------------------------------------------------------------------------------------------\n\n");
	}    

    tsp_die(_DIE, !(load_from_file || generate_random), "No valid instance generator specified, either -file or -n must be specified\n");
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
        tsp_die(_DIE,1,"Exiting... wrong parameters\n");
    }

}  
