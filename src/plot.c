#include "tsp.h"
#include <time.h>


void init_plot(tsp_instance_t* instance, enum tsp_plot_type_t pt){
    tsp_die(TSP_DEBUG_BASIC, !instance || is_plot_open(instance), "Invalid input to init_plot or plot already initialized\n");


    char command_f[] = "env -i DISPLAY=$DISPLAY PATH=$PATH gnuplot %s";
    char command[2* sizeof(command_f)] = { 0};
    char * flag = "";

    if(pt != TSP_PLOT_INTERACTIVE){
        flag = "-persist";
    }

    snprintf(command,sizeof(command),command_f,flag);

    // 'env -i' pulisce tutto l'ambiente. Ripristiniamo solo DISPLAY (per la grafica) 
    // e PATH (per trovare gnuplot), ignorando le librerie rotte di Snap.
    instance->gnuplotPipe = popen(command, "w");
  


    tsp_die(TSP_DEBUG_BASIC, !instance->gnuplotPipe, "Error: Unable to open Gnuplot.\n");

    //try to create a unique temporary file name for the plot data

    clock_t t = clock();
    int res = snprintf(instance->plot_filepath, sizeof(instance->plot_filepath), "tsp_plot_%ld.tmp", (long)t);
    tsp_die(TSP_DEBUG_BASIC, res < 0 || (long unsigned int)res >= sizeof(instance->plot_filepath), "Error: Unable to create a unique temporary file name for plotting.\n");

    FILE *tempData = fopen(instance->plot_filepath, "w");
    tsp_die(TSP_DEBUG_BASIC, !tempData, "Error: Unable to open temporary data file for plotting.\n");
    fclose(tempData); // just to create the file, it will be overwritten later with the actual data to plot

    instance->pt = pt;
}


void plot_tsp_optimal_solution(const tsp_instance_t *inst) {
    plot_tsp_solution(inst, &inst->optimal_solution);
}

void __int_write_tour_perm(FILE *file, const tsp_instance_t *instance, const tsp_solution_t *solution){
    for(int i=0; i<solution->n_vertex; i++){
        if(solution->tour[i] < 0){
            break;
        }

        int idx = solution->tour[i];
        tsp_die(TSP_DEBUG_BASIC,idx < 0 || idx >= instance->n_vertex,"Error: Tour vertex index out of bounds at position %d. Got %d, but expected between 0 and %d.\n", i, idx, instance->n_vertex - 1);

        // Added %d to write the node index as the third column
        fprintf(file, "%lf %lf %d\n", instance->points[idx].x, instance->points[idx].y, idx);
    }
    int first_idx = solution->tour[0];
    fprintf(file, "%lf %lf %d\n", instance->points[first_idx].x, instance->points[first_idx].y, first_idx); // close the tour by writing the first vertex again
}

// Pass the open pipe into the function!
void plot_tsp_solution(const tsp_instance_t *instance, const tsp_solution_t *sol) {
    if(!is_plot_open(instance)){
        tsp_log(TSP_LOG_WARNING, "Warning: Plot is not initialized. Call init_plot() before plotting.\n");
        return;
    }

    tsp_die(TSP_DEBUG_BASIC, !instance || !sol  || !sol->tour, "Invalid input to plot_tsp_solution\n");

    // Write to a temporary staging file first
    char staging_filepath[256];
    snprintf(staging_filepath, sizeof(staging_filepath), "%s.stage", instance->plot_filepath);
    
    FILE *tempData = fopen(staging_filepath, "w");
    tsp_die(TSP_DEBUG_BASIC, !tempData, "Error: Unable to open temporary data file.\n");

    __int_write_tour_perm(tempData, instance, sol);
    fclose(tempData); 

    // Atomically replace the old file with the new file
    // Gnuplot will never see an empty file this way
    rename(staging_filepath, instance->plot_filepath);
 

    fprintf(instance->gnuplotPipe, "set title 'TSP Solution - Cost: %.2f'\n", sol->cost);
    fprintf(instance->gnuplotPipe, "set xlabel 'X Coordinate'\n");
    fprintf(instance->gnuplotPipe, "set ylabel 'Y Coordinate'\n");
    fprintf(instance->gnuplotPipe, "set grid\n");
    fprintf(instance->gnuplotPipe, "set mouse\n");

    fprintf(instance->gnuplotPipe, "set style line 1 lc rgb 'blue' pt 7 ps 0.5 lw 2\n");

    // 4. Plot from the FILE.
    // We use two plot commands separated by a comma: 
    // - 'using 1:2' draws the lines and points.
    // - 'using 1:2:3' draws the labels from the 3rd column, offset slightly so they don't cover the point.
#if PLOT_PRINT_LABELS
    fprintf(instance->gnuplotPipe, 
            "plot '%s' using 1:2 with linespoints ls 1 title 'Tour', "
            "'%s' using 1:2:3 with labels font \",8\" offset char 0.5,0.5 notitle\n", 
            instance->plot_filepath, instance->plot_filepath);
#else
    fprintf(instance->gnuplotPipe, "plot '%s' with linespoints ls 1 title 'Tour'\n", instance->plot_filepath);
#endif
    // 5. Force the commands through the pipe
    fflush(instance->gnuplotPipe);
}

int __halt_until_input(){
    return getchar();
}

void close_plot(tsp_instance_t* instance){
    // Close the Gnuplot pipe
    if(!is_plot_open(instance)){return;} // already closed

    if(instance->pt == TSP_PLOT_INTERACTIVE){
        printf("resuming ... %c", __halt_until_input());
    }

    pclose(instance->gnuplotPipe);
    instance->gnuplotPipe = NULL;

    // Remove the temporary data file
    if (remove(instance->plot_filepath) != 0) {
        tsp_log(TSP_LOG_WARNING, "Warning: Unable to delete temporary plot data file '%s'.\n", instance->plot_filepath);
    }

    memset(instance->plot_filepath, 0, sizeof(instance->plot_filepath));
}


int is_plot_open(const tsp_instance_t* instance){
    return (int)(long)instance->gnuplotPipe;
}