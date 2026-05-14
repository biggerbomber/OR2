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
typedef struct {
    int thread_id;
    double *xstar;
    int *succ;
    int *comp;
    int *index;   // For CPLEX cut variables
    double *value;// For CPLEX cut coefficients
    double *rhs;  // For CPLEX cut RHS
    char *sense;  // For CPLEX cut sense
    int *rmatbeg; // For CPLEX cut row starts
} thread_workspace_t;

// 2. The Master Struct passed to CPLEX
typedef struct {
    tsp_instance_t *inst;
    int num_threads;
    int ncols;
    thread_workspace_t **workspaces; // Array of pointers to thread workspaces
} callback_data_t;

void sec_adder_callback(CPXCALLBACKCONTEXTptr context, tsp_instance_t* inst, int* comp, int ncomp, thread_workspace_t *workspace) {
    int current_nnz = 0;
    
    // We loop through every component found
    for (int k = 1; k <= ncomp; k++) {
        
        // Step 1: Calculate |S_k| (the cardinality of component k)
        int S_k = 0;
        for (int i = 0; i < inst->n_vertex; i++) {
            if (comp[i] == k) {
                S_k++;
            }
        }

        // Step 2: Build the constraint using the pre-allocated workspace arrays
        workspace->rmatbeg[k-1] = current_nnz;
        for (int i = 0; i < inst->n_vertex; i++) {
            if (comp[i] != k) continue; 
            
            for (int j = i + 1; j < inst->n_vertex; j++) { 
                if (comp[j] != k) continue; 
                
                workspace->index[current_nnz] = xpos(i, j, inst); 
                workspace->value[current_nnz] = 1.0;              
                current_nnz++;
            }
        }

        // Step 3: Implement the Right-Hand Side (<= |S_k| - 1)
        workspace->rhs[k-1] = S_k - 1.0;
        workspace->sense[k-1] = 'L'; 
    }

    // Step 4: Reject the candidate by injecting all SECs at once
    if (CPXcallbackrejectcandidate(context, ncomp, current_nnz, workspace->rhs, workspace->sense, workspace->rmatbeg, workspace->index, workspace->value)) {
        tsp_die(TSP_DEBUG_BASIC, 1, "CPXcallbackrejectcandidate() failed adding SEC.\n");
    }
}

int CPXPUBLIC branch_and_cut_callback(CPXCALLBACKCONTEXTptr context, CPXLONG contextid, void *cbhandle) {
    callback_data_t *cb_data = (callback_data_t *)cbhandle;
    tsp_instance_t *inst = cb_data->inst;

    // get thread id and dedicated memory for this thred
    int thread_id;
    CPXcallbackgetinfoint(context, CPXCALLBACKINFO_THREADID, &thread_id);
    thread_workspace_t *my_workspace = cb_data->workspaces[thread_id];
    
    int ncols = cb_data->ncols;

    switch(contextid){
        case CPX_CALLBACKCONTEXT_CANDIDATE: {
            double objval;
            CPXcallbackgetcandidatepoint(context, my_workspace->xstar, 0, ncols - 1, &objval);
            int ncomp = 0;
            build_sol(my_workspace->xstar, inst, my_workspace->succ, my_workspace->comp, &ncomp);
            if (ncomp > 1) {
                sec_adder_callback(
                    context, 
                    inst, 
                    my_workspace->comp, 
                    ncomp, 
                    my_workspace
                );
            }
            break;
        }
    }
    
    return 0; // 0 successfull callback, let CPLEX continue
}

/**
 * @brief Main exact optimization entry point.
 */
int TSPopt(tsp_instance_t *inst, double * cost_lb) { 
    tsp_log(TSP_LOG_RESULTS, "Starting CPLEX Exact Solver (Branch & Cut with SECs)...\n");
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
    
    CPXsetintparam(env, CPX_PARAM_SCRIND, (VERBOSE >= TSP_LOG_RESULTS) ? CPX_ON : CPX_OFF);
    CPXsetintparam(env, CPX_PARAM_RANDOMSEED, inst->seed);	
    CPXsetdblparam(env, CPX_PARAM_EPGAP, 0.0001);   // an optimality gap of 0.01 % is accepted
    CPXsetdblparam(env, CPX_PARAM_EPINT, 0.0);      // the tolerance in the returned sol is 0 (no 0.99999...)

    // Set the Time Limit
    double current_time = (double)time(NULL);
    double delta_time = current_time - inst->start_time_sec;
    double residual_time = inst->timelimit_sec - delta_time;
    
    if (residual_time <= 1.0) residual_time = 1.0; // Failsafe
    CPXsetdblparam(env, CPX_PARAM_TILIM, residual_time);

    int num_threads = 0;
    CPXgetintparam(env, CPX_PARAM_THREADS, &num_threads);
    if (num_threads == 0) {
        // If CPLEX is set to Auto (0), find out how many physical cores we have
        CPXgetnumcores(env, &num_threads); 
    }
    // Explicitly lock CPLEX to this number of threads so our array sizes match perfectly
    CPXsetintparam(env, CPX_PARAM_THREADS, num_threads);

    // 2. Allocate the Master Struct
    callback_data_t cb_data;
    cb_data.inst = inst;
    cb_data.num_threads = num_threads;
    cb_data.ncols = CPXgetnumcols(env, lp);
    cb_data.workspaces = (thread_workspace_t **) malloc(num_threads * sizeof(thread_workspace_t *));

    // 3. Dynamically allocate memory for each thread
    int ncols = cb_data.ncols;
    int max_edges = (inst->n_vertex * (inst->n_vertex - 1)) / 2; // Max size for SEC arrays

    for (int i = 0; i < num_threads; i++) {
        cb_data.workspaces[i] = (thread_workspace_t *) malloc(sizeof(thread_workspace_t));
        cb_data.workspaces[i]->thread_id = i;
        cb_data.workspaces[i]->xstar = (double *) calloc(ncols, sizeof(double));
        cb_data.workspaces[i]->succ = (int *) malloc(inst->n_vertex * sizeof(int));
        cb_data.workspaces[i]->comp = (int *) malloc(inst->n_vertex * sizeof(int));
        cb_data.workspaces[i]->index = (int *) malloc(max_edges * sizeof(int));
        cb_data.workspaces[i]->value = (double *) malloc(max_edges * sizeof(double));
        cb_data.workspaces[i]->rhs = (double *) malloc(inst->n_vertex * sizeof(double));
        cb_data.workspaces[i]->sense = (char *) malloc(inst->n_vertex * sizeof(char));
        cb_data.workspaces[i]->rmatbeg = (int *) malloc(inst->n_vertex * sizeof(int));
    }

    // 4. Attach the Callback
    // We tell CPLEX we want to be called for Candidate solutions
    CPXLONG contextmask = CPX_CALLBACKCONTEXT_CANDIDATE;
    if (CPXcallbacksetfunc(env, lp, contextmask, branch_and_cut_callback, &cb_data)) {
        tsp_die(TSP_DEBUG_BASIC, 1, "Failed to set callback function.\n");
    }

    // 5. THE ONE AND ONLY SOLVE
    // CPLEX will now solve the entire tree. Every time it finds a subtour, 
    // it will pause the thread, trigger our callback, add the cut, and resume automatically!
    error = CPXmipopt(env, lp); 

    // 6. Cleanup Callback Memory
    for (int i = 0; i < num_threads; i++) {
        free(cb_data.workspaces[i]->xstar);
        free(cb_data.workspaces[i]->succ);
        free(cb_data.workspaces[i]->comp);
        free(cb_data.workspaces[i]->index);
        free(cb_data.workspaces[i]->value);
        free(cb_data.workspaces[i]->rhs);
        free(cb_data.workspaces[i]->sense);
        free(cb_data.workspaces[i]->rmatbeg);
        free(cb_data.workspaces[i]);
    }
    free(cb_data.workspaces);

    int status = CPXgetstat(env, lp);
    ncols = CPXgetnumcols(env, lp);
    double *final_xstar = (double *) calloc(ncols, sizeof(double));

    if (status == CPXMIP_TIME_LIM_FEAS || status == CPXMIP_TIME_LIM_INFEAS) {
        tsp_log(TSP_LOG_INFO, "Time limit reached.\n");
    } else if (status == CPXMIP_OPTIMAL) {
        tsp_log(TSP_LOG_INFO, "Optimal solution found!\n");
    }

    // Attempt to get the best valid solution found (if any)
    if (CPXgetx(env, lp, final_xstar, 0, ncols - 1) == 0) {
        // We have a solution! Let's build it.
        int *final_succ = (int *) malloc(inst->n_vertex * sizeof(int));
        int *final_comp = (int *) malloc(inst->n_vertex * sizeof(int));
        int final_ncomp = 0;
        
        build_sol(final_xstar, inst, final_succ, final_comp, &final_ncomp);
        
        if (final_ncomp == 1) {
            // Save to incumbent
            if (inst->optimal_solution.tour) free(inst->optimal_solution.tour);
            inst->optimal_solution.tour = (int *) malloc(inst->n_vertex * sizeof(int));
            inst->optimal_solution.n_vertex = inst->n_vertex;

            inst->optimal_solution.tour[0] = 0;
            int idx = 0;
            for(int i = 1; i < inst->n_vertex; i++){
                inst->optimal_solution.tour[i] = final_succ[idx];
                idx = final_succ[idx];
            }

            CPXgetobjval(env, lp, &inst->optimal_solution.cost);
            tsp_log(TSP_LOG_RESULTS, "Final Tour Cost: %lf\n", inst->optimal_solution.cost);
        } else {
            tsp_log(TSP_LOG_WARNING, "CPLEX returned a solution with %d components. This should not happen with SECs.\n", final_ncomp);
        }

        free(final_succ);
        free(final_comp);
    } else {
        tsp_log(TSP_LOG_WARNING, "No integer solution found.\n");
    }
    
    // Always get the best lower bound available
    double lb_val;
    if (CPXgetbestobjval(env, lp, &lb_val) == 0) {
        *cost_lb = (lb_val < 1e+74) ? lb_val : PLUS_INF;
    } else {
        *cost_lb = PLUS_INF;
    }
    if (VERBOSE >= TSP_LOG_INFO) tsp_log(TSP_LOG_INFO, "Final Lower Bound: %lf\n", *cost_lb);
    
    free(final_xstar);
    CPXfreeprob(env, &lp);
    CPXcloseCPLEX(&env); 

    return 0;
}

int _compute_delta_patch(tsp_instance_t* instance, int* succ, int ind1, int ind2, double * delta){
    //we break the cycles at edges succ[ind1]->succ[ind1+1], succ[ind2]->succ[ind2+1]
    //option 1: new edges: succ[ind1]->succ[ind2], succ[ind1+1]->succ[ind2+1]
    double d1 = dist(succ[ind1], succ[ind2], instance)      + 
                dist(succ[ind1+1], succ[ind2+1], instance)  - 
                dist(succ[ind1], succ[ind1+1], instance)    - 
                dist(succ[ind2], succ[ind2+1], instance)    ; 

    //option 2: new edges: succ[ind1]->succ[ind2+1], succ[ind1+1]->succ[ind2]
    double d2 = dist(succ[ind1], succ[ind2+1], instance)    + 
                dist(succ[ind1+1], succ[ind2], instance)    - 
                dist(succ[ind1], succ[ind1+1], instance)    - 
                dist(succ[ind2], succ[ind2+1], instance)    ;

    if(d1<=d2){
        *delta = d1;
        return 1; //we return a flag for which option we chose
    }
    else {
        *delta = d2;
        return 0;
    }
}
//stub
void patching_heuristic(tsp_instance_t* instance, tsp_solution_t* solution, int * succ, int * comp, int ncomp){
    tsp_die(TSP_DEBUG_BASIC, !instance || !solution || ncomp<1|| !succ || !comp , "Invalid argument in patching heuristic!\n");
    tsp_log(TSP_LOG_INFO, "Starting patching heuristic...\n");
    //we merge everything into the first component
    int min_ind1 = -1;
    int min_ind2 = -1;
    int min_delta = PLUS_INF;
    int min_flag = -1;
    int flag = -1;
    for(int i = 1; i<instance->n_vertex;i++){
        if(comp[i]!=comp[0]){
            for(int j = i; comp[i]==comp[j+1]; j++){
                for(int k = 0; k<i; k++){
                    double delta;
                    flag = _compute_delta_patch(instance,succ,j,k,&delta);

                    if(delta<min_delta){
                        min_delta = delta;
                        min_ind1 = j;
                        min_ind2 = k;
                        min_flag = flag;
                    }
                }
            }

            //compute move
        }
    }

    return;
}