#include <ilcplex/cplex.h>
#include "tsp.h"

// Internal helper functions (encapsulated within this unit)
static int xpos(int i, int j, tsp_instance_t *inst);
static void build_model(tsp_instance_t *inst, CPXENVptr env, CPXLPptr lp);
static void build_sol(const double *xstar, tsp_instance_t *inst, int *succ, int *comp, int *ncomp);

/**
 * @brief Indexing function for binary variables x(i,j) where i < j.
 */
static int xpos(int i, int j, tsp_instance_t *inst) { 
    if (i == j) tsp_die(TSP_DEBUG_BASIC, 1, "Error: i == j in xpos. Edges must connect distinct nodes.\n");
    if (i > j) return xpos(j, i, inst);
    int pos = i * inst->n_vertex + j - ((i + 1) * (i + 2)) / 2;
    return pos;
}

/**
 * @brief Builds the base TSP model with degree constraints using CPLEX.
 */
static void build_model(tsp_instance_t *inst, CPXENVptr env, CPXLPptr lp) {    
    char binary = 'B'; 
    char **cname = (char **) calloc(1, sizeof(char *));
    cname[0] = (char *) calloc(100, sizeof(char));

    for (int i = 0; i < inst->n_vertex; i++) {
        for (int j = i + 1; j < inst->n_vertex; j++) {
            sprintf(cname[0], "x(%d,%d)", i + 1, j + 1);
            double obj = dist(i, j, inst); 
            double lb = 0.0;
            double ub = 1.0;
            if (CPXnewcols(env, lp, 1, &obj, &lb, &ub, &binary, cname)) {
                tsp_die(TSP_DEBUG_BASIC, 1, "Error: CPXnewcols failed.\n");
            }
        }
    } 

    int *index = (int *) calloc(inst->n_vertex, sizeof(int));
    double *value = (double *) calloc(inst->n_vertex, sizeof(double));

    for (int h = 0; h < inst->n_vertex; h++) {
        double rhs = 2.0;
        char sense = 'E'; 
        sprintf(cname[0], "degree(%d)", h + 1);   
        int nnz = 0;
        for (int i = 0; i < inst->n_vertex; i++) {
            if (i == h) continue;
            index[nnz] = xpos(i, h, inst);
            value[nnz] = 1.0;
            nnz++;
        }
        int izero = 0;
        if (CPXaddrows(env, lp, 0, 1, nnz, &rhs, &sense, &izero, index, value, NULL, &cname[0])) {
            tsp_die(TSP_DEBUG_BASIC, 1, "Error: CPXaddrows failed.\n");
        }
    } 

    free(value);
    free(index);
    free(cname[0]);
    free(cname);

    if (VERBOSE >= TSP_LOG_INFO) CPXwriteprob(env, lp, "model.lp", NULL);   
}

/**
 * @brief Rebuilds the tour sequence from the CPLEX solution.
 */
static void build_sol(const double *xstar, tsp_instance_t *inst, int *succ, int *comp, int *ncomp) {   
    *ncomp = 0;
    for (int i = 0; i < inst->n_vertex; i++) {
        succ[i] = -1;
        comp[i] = -1;
    }
    
    for (int start = 0; start < inst->n_vertex; start++) {
        if (comp[start] >= 0) continue; 

        (*ncomp)++;
        int i = start;
        int done = 0;
        while (!done) {
            comp[i] = *ncomp;
            done = 1;
            for (int j = 0; j < inst->n_vertex; j++) {
                if (i != j && xstar[xpos(i, j, inst)] > 0.5 && comp[j] == -1) {
                    succ[i] = j;
                    i = j;
                    done = 0;
                    break;
                }
            }
        }	
        succ[i] = start; 
    }
}

/**
 * @brief Main exact optimization entry point.
 */
int TSPopt(tsp_instance_t *inst) {  
    int error;
    CPXENVptr env = CPXopenCPLEX(&error);
    if (error) tsp_die(TSP_DEBUG_BASIC, 1, "Error: CPXopenCPLEX() failed.\n");
    
    CPXLPptr lp = CPXcreateprob(env, &error, "TSP model"); 
    if (error) tsp_die(TSP_DEBUG_BASIC, 1, "Error: CPXcreateprob() failed.\n");

    build_model(inst, env, lp);
    
    CPXsetintparam(env, CPX_PARAM_SCRIND, (VERBOSE >= TSP_LOG_INFO) ? CPX_ON : CPX_OFF);
    CPXsetintparam(env, CPX_PARAM_RANDOMSEED, 123456);	
    
    if (inst->timelimit_sec > 0) {
        CPXsetdblparam(env, CPX_PARAM_TILIM, inst->timelimit_sec);
    }

    error = CPXmipopt(env, lp);
    if (error) {
        tsp_log(TSP_LOG_WARNING, "CPXmipopt() returned error code %d\n", error);
    }

    int ncols = CPXgetnumcols(env, lp);
    double *xstar = (double *) calloc(ncols, sizeof(double));
    if (CPXgetx(env, lp, xstar, 0, ncols - 1)) {
        tsp_log(TSP_LOG_WARNING, "CPXgetx() failed.\n");
    } else {
        int *succ = (int *) malloc(inst->n_vertex * sizeof(int));
        int *comp = (int *) malloc(inst->n_vertex * sizeof(int));
        int ncomp = 0;
        
        build_sol(xstar, inst, succ, comp, &ncomp);
        
        if (inst->optimal_solution.tour) free(inst->optimal_solution.tour);
        inst->optimal_solution.tour = (int *) malloc(inst->n_vertex * sizeof(int));
        inst->optimal_solution.n_vertex = inst->n_vertex;
        
        int tour_idx = 0;
        for (int c = 1; c <= ncomp; c++) {
            int start_node = -1;
            for (int i = 0; i < inst->n_vertex; i++) {
                if (comp[i] == c) {
                    start_node = i;
                    break;
                }
            }
            int curr = start_node;
            do {
                inst->optimal_solution.tour[tour_idx++] = curr;
                curr = succ[curr];
            } while (curr != start_node);
        }

        double objval;
        CPXgetobjval(env, lp, &objval);
        inst->optimal_solution.cost = objval;
        
        tsp_log(TSP_LOG_RESULTS, "CPLEX solution found. Cost: %lf, Components: %d\n", objval, ncomp);

        free(succ);
        free(comp);
    }
    
    free(xstar);
    CPXfreeprob(env, &lp);
    CPXcloseCPLEX(&env); 

    return 0;
}
