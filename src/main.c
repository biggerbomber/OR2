#include <stdio.h>
#include "tsp.h"


int parse_command_line(int argc, char** argv, tsp_instance_t *inst, char* file_name);
char g_tune_method[100] = {0};
char g_perfprof_group[100] = {0};
void tune_hyperparameters(char* method);
/*
  | berlin52 │ 52            │ EUC_2D           │ GAP =
  │ kroA200  │ 200           │ EUC_2D           │ GAP =
  │ d493     │ 493           │ EUC_2D           │ GAP =
  │ pr1002   │ 1002          │ EUC_2D           │ GAP =

   1 ./build/TSP -f berlin52 --compare -tl 60
   2 ./build/TSP -f kroA200 --compare -tl 60
   3 ./build/TSP -f d493 --compare -tl 60
   4 ./build/TSP -f pr1002 --compare -tl 60

*/

void compare_solvers(int argc, char** argv) {
    tsp_instance_t instance;
    init_instance(&instance);
    char file_name[100] = {0};
    parse_command_line(argc, argv, &instance, file_name);

    if (instance.generate_randomly) {
        generate_random_instance(&instance);
    } else {
        load_tsp_instance(&instance, file_name);
    }
    compute_distances_matrix(&instance);

    double lb = 0;
    tsp_solution_t sol_cplex, sol_hexaly;
    init_solution(&sol_cplex);
    init_solution(&sol_hexaly);
    sol_cplex.tour = (int*)safe_malloc((instance.n_vertex + 1) * sizeof(int));
    sol_hexaly.tour = (int*)safe_malloc((instance.n_vertex + 1) * sizeof(int));
    sol_cplex.n_vertex = instance.n_vertex;
    sol_hexaly.n_vertex = instance.n_vertex;

    // 1. Solve with CPLEX
    tsp_log(TSP_LOG_INFO, "Benchmarking CPLEX (Branch & Cut) with Hotstart...\n");
    start_timer(&instance);
    double start_cplex = (double)time(NULL);
    TSPoptDynamicBrancandCut(&instance, &lb, 1);
    double end_cplex = (double)time(NULL); // Simple time tracking for bench
    double time_cplex = end_cplex - start_cplex;
    copy_solution(&sol_cplex, &instance.optimal_solution);

    // 2. Solve with Hexaly
    tsp_log(TSP_LOG_INFO, "Benchmarking Hexaly...\n");
    start_timer(&instance);
    double start_hexaly = instance.start_time_sec;
    solve_hexaly(&instance, &sol_hexaly);
    double end_hexaly = (double)time(NULL);
    double time_hexaly = end_hexaly - start_hexaly;

    // Report
    tsp_log(TSP_LOG_RESULTS, "\n--------------------------------------------------\n");
    tsp_log(TSP_LOG_RESULTS, "SOLVER COMPARISON REPORT:\n");
    tsp_log(TSP_LOG_RESULTS, "CPLEX  - Cost: %10.2f | Time: %6.2fs\n", sol_cplex.cost, time_cplex);
    tsp_log(TSP_LOG_RESULTS, "Hexaly - Cost: %10.2f | Time: %6.2fs\n", sol_hexaly.cost, time_hexaly);
    
    double gap = 100.0 * (sol_hexaly.cost - sol_cplex.cost) / sol_cplex.cost;
    tsp_log(TSP_LOG_RESULTS, "Relative Gap: %.4f%%\n", gap);
    tsp_log(TSP_LOG_RESULTS, "--------------------------------------------------\n");

    free_tsp_solution(&sol_cplex);
    free_tsp_solution(&sol_hexaly);
    free_tsp_instance(&instance);
}

void test_exact(int argc, char** argv) {
    double lb=0;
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
    tsp_log(TSP_LOG_INFO, "Solving TSP (Branch & Cut) using CPLEX exact solver...\n");
    TSPoptDynamicBrancandCut(&instance, &lb, 1);

    // Plot and report
    plot_tsp_optimal_solution(&instance);
    
    tsp_log(TSP_LOG_RESULTS, "CPLEX exact solver finished. Cost: %lf, Lower Bound: %lf\n", 
            instance.optimal_solution.cost, lb);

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
        grasp_nearest_neighbor_heuristic(&instance, &solution, 1);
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

    candidate.tour = (int*)safe_malloc(instance.n_vertex * sizeof(int));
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
        taboo_search(&instance, &candidate, 0, 50, 0.25); // min_taboo_tenure, max_taboo_tenure, slope
        break;
    case TSP_GEN_ALG:
        refining_heuristic_2opt(&instance, &candidate);
        genetic_algorithm(&instance, &candidate, 10, 10000);
        break;
    case TSP_HEXALY:
        tsp_log(TSP_LOG_INFO, "Solving with Hexaly...\n");
        solve_hexaly(&instance, &candidate);
        break;
    default:
        tsp_die(TSP_DEBUG_BASIC, 1, "Invalid refining solution type specified in instance\n");
        break;
    }

    copy_solution(&instance.optimal_solution, &candidate);
    plot_tsp_optimal_solution(&instance);
    check_optimal_tour(&instance);

    free_tsp_solution(&candidate);
    free_tsp_instance(&instance);
    
    return 0;

}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);

    /* ── Run test suite if --test is passed ── */
    if (argc >= 2 && strcmp(argv[1], "--test") == 0) {
        run_test_suite();
        return 0;
    }

    tsp_instance_t dummy_inst;
    init_instance(&dummy_inst);
    char dummy_file[100] = {0};
    int mode = parse_command_line(argc, argv, &dummy_inst, dummy_file);
    free_tsp_instance(&dummy_inst);

    if (mode == 3) {
        tune_hyperparameters(g_tune_method);
    } else if (mode == 4) {
        return generate_performance_profile(g_perfprof_group);
    } else if (mode == 1) {
        test_exact(argc, argv);
    } else if (mode == 2) {
        compare_solvers(argc, argv);
    } else {
        run(argc, argv);
    }
    
    return 0;
}

int parse_command_line(int argc, char** argv, tsp_instance_t *inst, char* file_name) 
{ 
	for(int i=0; i<argc; i++){
        tsp_log(TSP_LOG_INFO,"argv[%d]: %s\n", i, argv[i]);
    }
  
    int load_from_file = 0;
    int generate_random = 0;   
    int do_refining = 0;
    int is_exact = 0; // 0: heuristic, 1: exact, 2: compare

    int help = 0; if ( argc < 1 ) help = 1;	

    for ( int i = 1; i < argc; i++ ) 
    { 
        if ( strcmp(argv[i],"-file") == 0 ) { if (i+1 < argc) { strcpy(file_name, argv[++i]); load_from_file = 1; } continue; } 	            
        if ( strcmp(argv[i],"-input") == 0 ) { if (i+1 < argc) { strcpy(file_name, argv[++i]); load_from_file = 1; } continue; } 			    
        if ( strcmp(argv[i],"-f") == 0 ) { if (i+1 < argc) { strcpy(file_name, argv[++i]); load_from_file = 1; } continue; } 				    
        if ( strcmp(argv[i],"-time_limit") == 0 ) { if (i+1 < argc) { inst->timelimit_sec = atof(argv[++i]); } continue; }	                    
        if ( strcmp(argv[i],"-tl") == 0 ) { if (i+1 < argc) { inst->timelimit_sec= atof(argv[++i]); } continue; }                              
        if ( strcmp(argv[i],"-n") == 0 ) { if (i+1 < argc) { inst->n_vertex = atoi(argv[++i]); generate_random = 1; } continue; } 				
        if ( strcmp(argv[i],"-seed") == 0 ) { if (i+1 < argc) { inst->seed = atoi(argv[++i]); } continue; }                                    
        if ( strcmp(argv[i],"-ref") == 0 ) { if (i+1 < argc) { inst->refining_sol_type = parse_refining_sol_type(argv[++i]); do_refining = 1; } continue; }	            
        if ( strcmp(argv[i], "-gen_time") == 0 ) { if (i+1 < argc) { inst->fraction_time_for_greedy_sol = atof(argv[++i]); } continue; }        
        if ( strcmp(argv[i], "-cnstr") == 0 ) { if (i+1 < argc) { inst->greedy_sol_type = parse_greedy_sol_type(argv[++i]); } continue; }       
        if ( strcmp(argv[i],"-exact") == 0 ) { 
            is_exact = 1; 
            if (i+1 < argc && (strcmp(argv[i+1], "yes") == 0 || strcmp(argv[i+1], "no") == 0)) {
                if (strcmp(argv[i+1], "no") == 0) is_exact = 0;
                i++;
            }
            continue; 
        }
        if ( strcmp(argv[i], "--compare") == 0 ) { is_exact = 2; continue; }
        if ( strcmp(argv[i], "--tune") == 0 ) {
            is_exact = 3;
            if (i+1 < argc) { strcpy(g_tune_method, argv[++i]); }
            continue;
        }
        if ( strcmp(argv[i], "--perfprof") == 0 ) {
            is_exact = 4;
            if (i+1 < argc) { strcpy(g_perfprof_group, argv[++i]); }
            continue;
        }
        if ( strcmp(argv[i],"-help") == 0 ) { help = 1; continue; } 									                    
    if ( strcmp(argv[i],"--help") == 0 ) { help = 1; continue; } 									                    

        printf("Other type of arguments: %s\n", argv[i]);
    }      


    if ( help || (VERBOSE >= TSP_LOG_INFO) )		
    {
    printf("\n\navailable parameters (vers. 03-mar-2026) --------------------------------------------------\n\n");
    printf("-file|-input|-f %s\n", !strcmp(file_name,"") ? file_name : "none"); 
    printf("-time_limit|-tl %lf\n", inst->timelimit_sec ); 
        printf("-n %d\n", inst->n_vertex);
        printf("-seed %d\n", inst->seed); 
        printf("-gen_time %lf\n", inst->fraction_time_for_greedy_sol);
        printf("-cnstr %s\n", inst->greedy_sol_type == TSP_NEAREST_NEIGHBOR ? "nn" : "em");
        printf("-refinement %s\n", inst->refining_sol_type == TSP_2OPT ? "2opt" : "none");
        printf("-exact %s\n", is_exact == 1 ? "yes" : (is_exact == 2 ? "compare" : "no"));
        printf("--compare (benchmarks CPLEX vs Hexaly)\n");
        printf("--perfprof HEURISTIC|EXACT|MATHEURISTIC|HEXALY\n");
    printf("\nenter -help or --help for help\n");
    printf("----------------------------------------------------------------------------------------------\n\n");
    }
    if (is_exact != 3 && is_exact != 4) {
        tsp_die(_DIE, !(load_from_file || generate_random), "No valid instance generator specified, either -file or -n must be specified\n");
    }
    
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

    return is_exact;
}

#include <time.h>

void tune_hyperparameters(char* method) {
    FILE* cost_file = NULL;
    FILE* time_file = NULL;

    int n_params = 5;
    double params[18], params_2[18], params_3[18];
    char param_names[18][64];
    
    int m_idx = -1; // 0=GRASP, 1=VNS, 2=GA, 3=TABOO, 4=HF, 5=LB

    if (strcmp(method, "GRASP") == 0) {
        m_idx = 0;
        cost_file = fopen("grasp_tune_cost.csv", "w");
        time_file = fopen("grasp_tune_time.csv", "w");
        params[0]=1; params[1]=2; params[2]=3; params[3]=5; params[4]=10;
        for(int i=0;i<5;i++) sprintf(param_names[i], "k=%.0f", params[i]);
    } else if (strcmp(method, "VNS") == 0) {
        m_idx = 1;
        cost_file = fopen("vns_tune_cost.csv", "w");
        time_file = fopen("vns_tune_time.csv", "w");
        int max_no_improv[] = {2000, 4000};
        int max_no_improv_perturb[] = {10, 30, 60};
        int k_max[] = {10, 50, 100};
        n_params = 0;
        for (int i=0; i<2; i++) for (int j=0; j<3; j++) for (int k=0; k<3; k++) {
            params[n_params] = max_no_improv[i];
            params_2[n_params] = max_no_improv_perturb[j];
            params_3[n_params] = k_max[k];
            sprintf(param_names[n_params], "no_imp=%.0f;pert=%.0f;k=%.0f", params[n_params], params_2[n_params], params_3[n_params]);
            n_params++;
        }
    } else if (strcmp(method, "GENETIC_ALGORITHM") == 0) {
        m_idx = 2;
        cost_file = fopen("ga_tune_cost.csv", "w");
        time_file = fopen("ga_tune_time.csv", "w");
        params[0]=10; params[1]=50; params[2]=100; params[3]=200; params[4]=500;
        for(int i=0;i<5;i++) sprintf(param_names[i], "pop=%.0f", params[i]);
    } else if (strcmp(method, "TABOO_SEARCH") == 0) {
        m_idx = 3;
        cost_file = fopen("taboo_tune_cost.csv", "w");
        time_file = fopen("taboo_tune_time.csv", "w");
        int min_tenure[] = {0, 10};
        int max_tenure[] = {20, 50, 80};
        double slope[] = {0.25, 0.5, 0.75};
        n_params = 0;
        for (int i=0; i<2; i++) for (int j=0; j<3; j++) for (int k=0; k<3; k++) {
            params[n_params] = min_tenure[i];
            params_2[n_params] = max_tenure[j];
            params_3[n_params] = slope[k];
            sprintf(param_names[n_params], "min=%.0f;max=%.0f;slope=%.2f", params[n_params], params_2[n_params], params_3[n_params]);
            n_params++;
        }
    } else if (strcmp(method, "HARD_FIXING") == 0) {
        m_idx = 4;
        cost_file = fopen("hf_tune_cost.csv", "w");
        time_file = fopen("hf_tune_time.csv", "w");
        params[0]=0.1; params[1]=0.3; params[2]=0.5; params[3]=0.7; params[4]=0.9;
        for(int i=0;i<5;i++) sprintf(param_names[i], "p=%.1f", params[i]);
    } else if (strcmp(method, "LOCAL_BRANCHING") == 0) {
        m_idx = 5;
        cost_file = fopen("lb_tune_cost.csv", "w");
        time_file = fopen("lb_tune_time.csv", "w");
        params[0]=5; params[1]=10; params[2]=20; params[3]=30; params[4]=50;
        for(int i=0;i<5;i++) sprintf(param_names[i], "k=%.0f", params[i]);
    } else {
        printf("Tuning for %s is not implemented yet.\n", method);
        return;
    }

    if (!cost_file || !time_file) {
        printf("Failed to open CSV files.\n");
        return;
    }

    // Write headers
    fprintf(cost_file, "%d", n_params);
    fprintf(time_file, "%d", n_params);
    for (int i=0; i<n_params; i++) {
        fprintf(cost_file, ",%s", param_names[i]);
        fprintf(time_file, ",%s", param_names[i]);
    }
    fprintf(cost_file, "\n");
    fprintf(time_file, "\n");

    srand(12345); // Global seed for random n_vertex generation

    for (int i = 0; i < 15; i++) {
        srand(12345 + i);
        int size_tier = i / 5;
        int n_vertex;
        double timelimit;
        if (size_tier == 0) {
            n_vertex = 20 + (rand() % 81);
            timelimit = 5.0;
        } else if (size_tier == 1) {
            n_vertex = 200 + (rand() % 301);
            timelimit = 15.0;
        } else {
            n_vertex = 1000 + (rand() % 1001);
            timelimit = 60.0;
        }

        tsp_instance_t instance;
        init_instance(&instance);
        instance.n_vertex = n_vertex;
        instance.seed = i + 1;
        instance.timelimit_sec = timelimit;
        
        generate_random_instance(&instance);
        if (IS_DISTANCES_ENABLED) {
            compute_distances_matrix(&instance);
        }

        tsp_solution_t starting_solution;
        init_solution(&starting_solution);
        if (m_idx != 0) {
            starting_solution.n_vertex = instance.n_vertex;
            starting_solution.tour = (int*)safe_malloc((starting_solution.n_vertex + 1) * sizeof(int));
            reset_timer(&instance);
            start_timer(&instance);
            nearest_neighbor_heuristic(&instance, &starting_solution);
        }

        // Run tuning for each parameter value
        fprintf(cost_file, "inst_%d_%d", i, n_vertex);
        fprintf(time_file, "inst_%d_%d", i, n_vertex);

        for (int j = 0; j < n_params; j++) {
            tsp_solution_t sol;
            init_solution(&sol);
            sol.n_vertex = instance.n_vertex;
            sol.tour = (int*)safe_malloc((sol.n_vertex + 1) * sizeof(int));
            
            reset_timer(&instance);
            start_timer(&instance);

            // Generate a starting solution for refining heuristics
            if (m_idx != 0) {
                copy_solution(&sol, &starting_solution);
                free_tsp_solution(&instance.optimal_solution);
                copy_solution(&instance.optimal_solution, &starting_solution);
                srand(instance.seed);
            }

            double start_time = (double)clock() / CLOCKS_PER_SEC;
            
            if (m_idx == 0) grasp_nearest_neighbor_heuristic(&instance, &sol, (int)params[j]);
            else if (m_idx == 1) vns(&instance, &sol, (int)params[j], (int)params_2[j], (int)params_3[j]);
            else if (m_idx == 2) genetic_algorithm(&instance, &sol, (int)params[j], 1000);
            else if (m_idx == 3) taboo_search(&instance, &sol, (int)params[j], (int)params_2[j], params_3[j]);
            else if (m_idx == 4) hard_fixing(&instance, &sol, params[j]);
            else if (m_idx == 5) local_branching(&instance, &sol, (int)params[j], 5);
            
            double end_time = (double)clock() / CLOCKS_PER_SEC;
            double elapsed = end_time - start_time;
            
            fprintf(cost_file, ",%lf", m_idx == 0 ? sol.cost : instance.optimal_solution.cost);
            fprintf(time_file, ",%lf", elapsed);
            
            free_tsp_solution(&sol);
        }
        
        fprintf(cost_file, "\n");
        fprintf(time_file, "\n");
        fflush(cost_file);
        fflush(time_file);

        free_tsp_solution(&starting_solution);
        free_tsp_instance(&instance);
        printf("Tuned instance %d/%d (n=%d) for %s\n", i+1, 15, n_vertex, method);
    }

    fclose(cost_file);
    fclose(time_file);
    printf("Tuning complete. Results written to %s_tune_cost.csv and %s_tune_time.csv\n", method, method);
}
