#include <ilcplex/cplex.h>
#include "tsp.h"

#define CPX_MAX_NODES 2100000000

/**
 * @brief Indexing function for binary variables x(i,j) where i < j.
 */
int xpos(int i, int j, tsp_instance_t *inst) { 
    if (i == j) tsp_die(TSP_DEBUG_BASIC, 1, "Error: i == j in xpos. Edges must connect distinct nodes.\n");
    if (i > j) return xpos(j, i, inst);
    int pos = i * inst->n_vertex + j - ((i + 1) * (i + 2)) / 2;
    return pos;
}

/**
 * @brief Builds the base TSP model with degree constraints using CPLEX.
 */
void build_model(tsp_instance_t *inst, CPXENVptr env, CPXLPptr lp) {    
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
void build_sol(const double *xstar, tsp_instance_t *inst, int *succ, int *comp, int *ncomp) {   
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

void sec_adder(tsp_instance_t* inst, CPXENVptr env, CPXLPptr lp, int* comp, int ncomp){
    for (int k = 1; k <= ncomp; k++) {
    
        // Step 1: Calculate |S_k| (the cardinality of component k)
        int S_k = 0;
        for (int i = 0; i < inst->n_vertex; i++) {
            if (comp[i] == k) {
                S_k++;
            }
        }

        // Step 2: Allocate CPLEX arrays. 
        // The maximum number of edges in a component of size S_k is (S_k * (S_k - 1)) / 2
        int max_edges = (S_k * (S_k - 1)) / 2;
        int *index = (int *) malloc(max_edges * sizeof(int));
        double *value = (double *) malloc(max_edges * sizeof(double));
        int nnz = 0; // Number of non-zero coefficients

        // Step 3: Implement sum_{i<j : comp[i]=comp[j]=k} (1 * x_{ij})
        for (int i = 0; i < inst->n_vertex; i++) {
            if (comp[i] != k) continue; // i must be in component k
            
            for (int j = i + 1; j < inst->n_vertex; j++) { // Ensure i < j
                if (comp[j] != k) continue; // j must also be in component k
                
                index[nnz] = xpos(i, j, inst); // Get the CPLEX column index for x_ij
                value[nnz] = 1.0;              // The coefficient is 1.0
                nnz++;
            }
        }

        // Step 4: Implement the Right-Hand Side (<= |S_k| - 1)
        double rhs = S_k - 1.0;
        char sense = 'L'; // 'L' means Less than or equal (<=)
        int izero = 0;
        
        // Step 5: Send the row to CPLEX
        if (CPXaddrows(env, lp, 0, 1, nnz, &rhs, &sense, &izero, index, value, NULL, NULL)) {
            tsp_die(TSP_DEBUG_BASIC, 1, "CPXaddrows() failed adding SEC.\n");
        }

        // Clean up memory for the next component
        free(index);
        free(value);
    }
}

/**
 * @brief Main exact optimization entry point.
 */
int TSPopt(tsp_instance_t *inst, double * cost_lb) { 
    tsp_log(TSP_LOG_INFO, "Starting TSPopt!\n");
    if(is_time_expired(inst)){ 
        *cost_lb = PLUS_INF; //no solution found, no lowerbound found
        return 0;
    }
    int error;
    CPXENVptr env = CPXopenCPLEX(&error);
    if (error) tsp_die(TSP_DEBUG_BASIC, 1, "Error: CPXopenCPLEX() failed.\n");
    
    CPXLPptr lp = CPXcreateprob(env, &error, "TSP model"); 
    if (error) tsp_die(TSP_DEBUG_BASIC, 1, "Error: CPXcreateprob() failed.\n");

    build_model(inst, env, lp);
    
    CPXsetintparam(env, CPX_PARAM_SCRIND, (VERBOSE >= TSP_LOG_INFO) ? CPX_ON : CPX_OFF);
    CPXsetintparam(env, CPX_PARAM_RANDOMSEED, inst->seed);	
    CPXsetdblparam(env, CPX_PARAM_EPGAP, 0.0001);   // an optimality gap of 0.01 % is accepted
    CPXsetdblparam(env, CPX_PARAM_EPINT, 0.0);      // the tolerance in the returned sol is 0 (no 0.99999...)

    double current_time = (double)time(NULL);
    double delta_time = current_time - inst->start_time_sec;
    double residual_time = inst->timelimit_sec - delta_time;
    
    int ncols = CPXgetnumcols(env, lp);
    double *xstar = (double *) calloc(ncols, sizeof(double));
    int *succ = (int *) malloc(inst->n_vertex * sizeof(int));
    int *comp = (int *) malloc(inst->n_vertex * sizeof(int));
    int ncomp = 2;
    *cost_lb = 0;

    int time_exp = 0;
    while(1){
        if(is_time_expired(inst)){
            time_exp = 1;
            tsp_log(TSP_LOG_INFO, "Time has expired without finding the optimal solution...\n");
            break;
        }
        if (inst->timelimit_sec > EPSILON) {
            CPXsetdblparam(env, CPX_PARAM_TILIM, residual_time > 0 ? residual_time : 0);
        }

        if(ncomp!=1){
            CPXsetintparam(env, CPX_PARAM_INTSOLLIM, 1); //abort if a integer solution is found
            int error = CPXmipopt(env, lp);
            if (error) {
                tsp_log(TSP_LOG_WARNING, "CPXmipopt() returned error code %d\n", error);
            }

            if (CPXgetx(env, lp, xstar, 0, ncols - 1)) {
                tsp_log(TSP_LOG_WARNING, "CPXgetx() failed.\n");
                break;
            }
            ncomp = 0;
                
            build_sol(xstar, inst, succ, comp, &ncomp);

            tsp_log(TSP_LOG_INFO, "Current LP model has found a solution with %i components!\n", ncomp);

            if(ncomp>1){ //add SECS
                sec_adder(inst, env, lp, comp, ncomp);
            }
        }
        else{
            tsp_log(TSP_LOG_INFO, "Valid tour found. Solving to true optimality...\n");
            
            // Restore default limit on number of integer solution cplex can explore (effectively infinite)
            CPXsetintparam(env, CPX_PARAM_INTSOLLIM, CPX_MAX_NODES); 
            CPXsetdblparam(env, CPX_PARAM_TILIM, residual_time > 0 ? residual_time : 0);
            
            error = CPXmipopt(env, lp);
            if(error) {
                tsp_log(TSP_LOG_WARNING, "CPXmipopt() returned error code %d\n", error);
                return 1;
            }
            
            if (CPXgetx(env, lp, xstar, 0, ncols - 1)) {
                tsp_log(TSP_LOG_WARNING, "CPXgetx() failed during optimality proof.\n");
                break; 
            }
            build_sol(xstar, inst, succ, comp, &ncomp);

            if(ncomp==1){ //no more secs to add --> optimality
                break;
            }

        }

        //updating remaining time limit
        delta_time = (double)time(NULL) - current_time;
        current_time = (double)time(NULL);
        residual_time -=delta_time;

    }

    if(!time_exp && ncomp == 1){ 
        //save optimal solution in incumbment
        if (inst->optimal_solution.tour) free(inst->optimal_solution.tour);
        inst->optimal_solution.tour = (int *) malloc(inst->n_vertex * sizeof(int));
        inst->optimal_solution.n_vertex = inst->n_vertex;

        inst->optimal_solution.tour[0] = 0;
        int idx = 0;
        for(int i  = 1 ; i<inst->n_vertex; i++){
            inst->optimal_solution.tour[i]=succ[idx];
            idx = succ[idx];
        }

        CPXgetobjval(env, lp, &inst->optimal_solution.cost);
        CPXgetobjval(env, lp, cost_lb);
        
        tsp_log(TSP_LOG_RESULTS, "CPLEX solution found. Cost: %lf, Components: %d\n", inst->optimal_solution.cost, ncomp);
    }
    else{
        //save the lower bound in the variable but don't update the incumbent

        CPXgetbestobjval(env, lp, cost_lb); //save the lowerbound found by cplex
        patching_heuristic(inst, &inst->optimal_solution, succ, comp, ncomp); //merge the componets to give a valid cycle (dummy)
    }

    free(succ);
    free(comp);
    free(xstar);
    CPXfreeprob(env, &lp);
    CPXcloseCPLEX(&env); 

    return 0;
}
//stub
void patching_heuristic(tsp_instance_t* instance, tsp_solution_t* solution, int * succ, int * comp, int ncomp){

    return;
}