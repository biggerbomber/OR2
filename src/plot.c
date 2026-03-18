#include "tsp.h"
#include <time.h>


void init_plot(tsp_instance_t* instance){
    tsp_die(TSP_DEBUG_BASIC, !instance || instance->gnuplotPipe, "Invalid input to init_plot or plot already initialized\n");

    #ifdef __linux__
        // 'env -i' pulisce tutto l'ambiente. Ripristiniamo solo DISPLAY (per la grafica) 
        // e PATH (per trovare gnuplot), ignorando le librerie rotte di Snap.
        instance->gnuplotPipe = popen("env -i DISPLAY=$DISPLAY PATH=$PATH gnuplot -persist", "w");
    #else
        instance->gnuplotPipe = popen("gnuplot -persist", "w");
    #endif


    tsp_die(TSP_DEBUG_BASIC, !instance->gnuplotPipe, "Error: Unable to open Gnuplot.\n");

    //try to create a unique temporary file name for the plot data

    clock_t t = clock();
    int res = snprintf(instance->plot_filepath, sizeof(instance->plot_filepath), "tsp_plot_%ld.tmp", (long)t);
    tsp_die(TSP_DEBUG_BASIC, res < 0 || (long unsigned int)res >= sizeof(instance->plot_filepath), "Error: Unable to create a unique temporary file name for plotting.\n");

    FILE *tempData = fopen(instance->plot_filepath, "w");
    tsp_die(TSP_DEBUG_BASIC, !tempData, "Error: Unable to open temporary data file for plotting.\n");
    fclose(tempData); // just to create the file, it will be overwritten later with the actual data to plot

}


void plot_tsp_optimal_solution(const tsp_instance_t *inst) {
    plot_tsp_solution(inst, &inst->optimal_solution);
}


// Pass the open pipe into the function!
void plot_tsp_solution(const tsp_instance_t *instance, const tsp_solution_t *sol) {
    // Aggiunto il controllo per sol->successors al posto di sol->tour
    tsp_die(TSP_DEBUG_BASIC, !instance || !sol || !instance->gnuplotPipe || !sol->successors, "Invalid input to plot_tsp_solution\n");

    // 2. Write the tour to a temporary file (CRITICAL FOR ZOOMING)
    FILE *tempData = fopen(instance->plot_filepath, "w");
    tsp_die(TSP_DEBUG_BASIC, !tempData, "Error: Unable to open temporary data file for plotting.\n");

    // Send points by following the 'successors' chain to draw a continuous path
    int current_node = 0; // We can safely start from node 0
    for (int i = 0; i < sol->n_vertex; i++) {
        // Stampa il nodo corrente
        fprintf(tempData, "%lf %lf\n", instance->points[current_node].x, instance->points[current_node].y);
        
        // Salta al nodo successivo nel ciclo
        current_node = sol->successors[current_node];
    }

    // Close the loop by returning to the starting vertex (node 0)
    fprintf(tempData, "%lf %lf\n", instance->points[0].x, instance->points[0].y);
    
    // Close the file so Gnuplot can read it safely
    fclose(tempData); 

    //fprintf(instance->gnuplotPipe, "clear\n"); // Clear previous plot

    fprintf(instance->gnuplotPipe, "set title 'TSP Solution - Cost: %.2f'\n", sol->cost);
    fprintf(instance->gnuplotPipe, "set xlabel 'X Coordinate'\n");
    fprintf(instance->gnuplotPipe, "set ylabel 'Y Coordinate'\n");
    fprintf(instance->gnuplotPipe, "set grid\n");
    fprintf(instance->gnuplotPipe, "set style line 1 lc rgb 'blue' pt 7 ps 0.5 lw 2\n");

    // 4. Plot from the FILE, not the stream. 
    fprintf(instance->gnuplotPipe, "plot '%s' with linespoints ls 1 title 'Tour'\n", instance->plot_filepath);

    // 5. Force the commands through the pipe
    fflush(instance->gnuplotPipe);
}

void close_plot(tsp_instance_t* instance){
    // Close the Gnuplot pipe
    if(!instance->gnuplotPipe){return;} // already closed
    pclose(instance->gnuplotPipe);
    instance->gnuplotPipe = NULL;

    // Remove the temporary data file
    if (remove(instance->plot_filepath) != 0) {
        tsp_log(TSP_LOG_WARNING, "Warning: Unable to delete temporary plot data file '%s'.\n", instance->plot_filepath);
    }

    memset(instance->plot_filepath, 0, sizeof(instance->plot_filepath));
}