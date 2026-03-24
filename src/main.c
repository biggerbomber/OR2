#include <stdio.h>
#include "tsp.h"


void parse_command_line(int argc, char** argv, tsp_instance_t *inst, char* file_name); 

int main(int argc, char **argv) {

//thanks casucci
#ifdef _WIN32
    setup_windows_console();
#endif
    tsp_instance_t instance;
    tsp_solution_t solution;
    init_instance(&instance, TSP_IMPL_PERMUTATION);
    init_solution(&solution, TSP_IMPL_PERMUTATION);
    
    char file_name [100] = {0};

    parse_command_line(argc, argv, &instance, file_name);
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
        nearest_neighbor_heuristic(&instance);
        //extra_mileage_heuristic(&instance);
        start_timer(&instance); //restart timer before the local search, so the time limit is not affected by the construction phase
        instance.timelimit_sec = 40; // set a time limit for the local search, so it does not run indefinitely on large instances. This is just for testing purposes, it can be set from command line with -tl or -time_limit
        refining_heuristic_2opt(&instance);
        check_optimal_tour(&instance);

        plot_tsp_optimal_solution(&instance);
        free_tsp_instance(&instance);
        free_tsp_solution(&solution);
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

    int help = 0; if ( argc < 1 ) help = 1;	
	for ( int i = 1; i < argc; i++ ) 
	{ 
		if ( strcmp(argv[i],"-file") == 0 ) { strcpy(file_name, argv[++i]); load_from_file = 1; continue; } 	            // input file
		if ( strcmp(argv[i],"-input") == 0 ) { strcpy(file_name, argv[++i]); load_from_file = 1; continue; } 			    // input file
		if ( strcmp(argv[i],"-f") == 0 ) { strcpy(file_name, argv[++i]); load_from_file = 1; continue; } 				    // input file
		if ( strcmp(argv[i],"-time_limit") == 0 ) { inst->timelimit_sec = atof(argv[++i]); continue; }	                    // total time limit (in seconds)
        if ( strcmp(argv[i],"-tl") == 0 ) { inst->timelimit_sec= atof(argv[++i]) ; continue; }                              // total time limit (in seconds)
        if ( strcmp(argv[i],"-n") == 0 ) {  inst->n_vertex = atoi(argv[++i]); generate_random = 1;continue; } 				// generate random instance
        if( strcmp(argv[i],"-seed") == 0 ) {  inst->seed = atoi(argv[++i]); continue; } 						            // generate random instance
		if ( strcmp(argv[i],"-help") == 0 ) { help = 1; continue; } 									                    // help
		if ( strcmp(argv[i],"--help") == 0 ) { help = 1; continue; } 									                    // help
		help = 1;
    }      

    
	if ( help || (VERBOSE >= TSP_LOG_INFO) )		// print current parameters
	{
		printf("\n\navailable parameters (vers. 03-mar-2026) --------------------------------------------------\n");
		printf("-file|-input|-f %s\n", file_name); 
		printf("-time_limit|-tl %lf\n", inst->timelimit_sec); 
        printf("-n %d\n", inst->n_vertex);
        printf("-seed %d\n", inst->seed); 
		printf("\nenter -help or --help for help\n");
		printf("----------------------------------------------------------------------------------------------\n\n");
	}    

    tsp_die(__TSP_NO_DEBUG, !(load_from_file || generate_random), "No valid instance generator specified, either -file or -n must be specified\n");

	
	if ( help ) {
        printf("Skill issue!!! :)\n");
        tsp_die(__TSP_NO_DEBUG,1,"Exiting... wrong parameters\n");
    }

}  
