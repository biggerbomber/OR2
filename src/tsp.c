#include "tsp.h"



void plot_tsp_solution(const tsp_instance_t *inst, const tsp_solution_t *sol) {
    // 1. Safety check on pointers
    if ( DEBUG >=5 && (!inst || !sol || !inst->points || !sol->tour)) {
        assert(0 && "Invalid input to plot_tsp_solution");
        return;
    }

    // Open a pipe to Gnuplot
    // "-persistent" ensures that the plot window remains open
    // even after the C program finishes execution.
    FILE *gnuplotPipe = popen("gnuplot -persistent", "w");
    if (!gnuplotPipe) {
        assert(0 && "Error: Unable to open Gnuplot. Ensure it is installed.\n");
    }

    //  Send configuration commands to Gnuplot
    fprintf(gnuplotPipe, "set title 'TSP Solution - Cost: %.2f'\n", sol->cost);
    fprintf(gnuplotPipe, "set xlabel 'X Coordinate'\n");
    fprintf(gnuplotPipe, "set ylabel 'Y Coordinate'\n");
    fprintf(gnuplotPipe, "set grid\n");
    
    // Line style: blue color, filled circle marker (pt 7), thickness 2
    fprintf(gnuplotPipe, "set style line 1 lc rgb 'blue' pt 7 ps 1.5 lw 2\n");

    //  Plot command that reads data inline ('-')
    fprintf(gnuplotPipe, "plot '-' with linespoints ls 1 title 'Tour'\n");

    // Send points in the order specified by the 'tour' array
    for (int i = 0; i < sol->n_vertex; i++) {
        int idx = sol->tour[i];
        fprintf(gnuplotPipe, "%lf %lf\n", inst->points[idx].x, inst->points[idx].y);
    }

    // Close the loop by returning to the starting vertex
    int first_idx = sol->tour[0];
    fprintf(gnuplotPipe, "%lf %lf\n", inst->points[first_idx].x, inst->points[first_idx].y);

    // Signal Gnuplot the end of data input
    fprintf(gnuplotPipe, "e\n");

    // Close the pipe
    pclose(gnuplotPipe);
}
