#include <stdio.h>
#include "tsp.h"


void parse_command_line(int argc, char** argv, tsp_instance_t *inst, char* file_name); 

int main(int argc, char **argv) {
    tsp_instance_t instance;
    tsp_solution_t solution;
    init_istance(&instance);
    init_solution(&solution);
    
    char file_name [100] = {0};

    parse_command_line(argc, argv, &instance, file_name);
    if(DEBUG>=__TSP_NO_DEBUG){ //EARLY DEBUG ONLY TEST METHODS

        start_timer(&instance);

        load_tsp_instance_solution(&instance, &solution, file_name);
        compute_distances_matrix(&instance);
        check_tour(&instance, &solution);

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
		if ( strcmp(argv[i],"-file") == 0 ) { strcpy(file_name, argv[++i]); continue; } 	        // input file
		if ( strcmp(argv[i],"-input") == 0 ) { strcpy(file_name, argv[++i]); continue; } 			    // input file
		if ( strcmp(argv[i],"-f") == 0 ) { strcpy(file_name, argv[++i]); continue; } 				    // input file
		if ( strcmp(argv[i],"-time_limit") == 0 ) { inst->timelimit_sec = atof(argv[++i]); continue; }	// total time limit (in seconds)
        if ( strcmp(argv[i],"-tl") == 0 ) { inst->timelimit_sec= atof(argv[++i]) ; continue; }         //
		if ( strcmp(argv[i],"-help") == 0 ) { help = 1; continue; } 									// help
		if ( strcmp(argv[i],"--help") == 0 ) { help = 1; continue; } 									// help
		help = 1;
    }      

	if ( help || (VERBOSE >= TSP_LOG_INFO) )		// print current parameters
	{
		printf("\n\navailable parameters (vers. 03-mar-2026) --------------------------------------------------\n");
		printf("-file|-input|-f %s\n", file_name); 
		printf("-time_limit|-tl %lf\n", inst->timelimit_sec);  
		printf("\nenter -help or --help for help\n");
		printf("----------------------------------------------------------------------------------------------\n\n");
	}        
	
	if ( help ) {
        printf("Skill issue!!! :)\n");
        exit(1);
    }

}  
