#include <ilcplex/cplex.h>
#include "tsp.h"

#define CPX_MAX_NODES 2100000000

/**
 * @brief Indexing function for binary variables x(i,j) where i < j.
 */
int xpos(int i, int j, tsp_instance_t *inst) { 
    if (i == j) tsp_die(TSP_DEBUG_BASIC, 1, "Error: i == j in xpos. Edges must connect distinct nodes.\n");
    if (i > j) { int tmp = i; i = j; j = tmp; }
    int pos = i * inst->n_vertex + j - ((i + 1) * (i + 2)) / 2;
    return pos;
}

/**
 * @brief Builds the base TSP model with degree constraints using CPLEX.
 */
void build_model(tsp_instance_t *inst, CPXENVptr env, CPXLPptr lp) {    
    char binary = 'B'; 
    char **cname = (char **) safe_calloc(1, sizeof(char *));
    cname[0] = (char *) safe_calloc(100, sizeof(char));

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

    int *index = (int *) safe_calloc(inst->n_vertex, sizeof(int));
    double *value = (double *) safe_calloc(inst->n_vertex, sizeof(double));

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
    int* all_indices;
    thread_workspace_t **workspaces; // Array of pointers to thread workspaces
} callback_data_t;

// Forward declarations
void _setup_callback_data(CPXENVptr env, CPXLPptr lp, tsp_instance_t *inst, callback_data_t *cb_data);
void _free_callback_data(callback_data_t *cb_data);
void sec_adder_callback(CPXCALLBACKCONTEXTptr context, tsp_instance_t* inst, int* comp, int ncomp, thread_workspace_t *workspace, CPXLONG contextid);
int CPXPUBLIC branch_and_cut_callback(CPXCALLBACKCONTEXTptr context, CPXLONG contextid, void *cbhandle);

void _setup_callback_data(CPXENVptr env, CPXLPptr lp, tsp_instance_t *inst, callback_data_t *cb_data) {
    int num_threads = 0;
    CPXgetintparam(env, CPX_PARAM_THREADS, &num_threads);
    if (num_threads == 0) CPXgetnumcores(env, &num_threads); 
    CPXsetintparam(env, CPX_PARAM_THREADS, num_threads);

    cb_data->inst = inst;
    cb_data->num_threads = num_threads;
    cb_data->ncols = CPXgetnumcols(env, lp);
    cb_data->workspaces = (thread_workspace_t **) safe_malloc(num_threads * sizeof(thread_workspace_t *));

    int ncols = cb_data->ncols;
    int max_edges = (inst->n_vertex * (inst->n_vertex - 1)) / 2; 
    cb_data->all_indices = (int *) safe_malloc(ncols * sizeof(int)); 
    for (int j = 0; j < ncols; j++) cb_data->all_indices[j] = j;

    for (int i = 0; i < num_threads; i++) {
        cb_data->workspaces[i] = (thread_workspace_t *) safe_malloc(sizeof(thread_workspace_t));
        cb_data->workspaces[i]->thread_id = i;
        cb_data->workspaces[i]->xstar = (double *) safe_calloc(ncols, sizeof(double));
        cb_data->workspaces[i]->succ = (int *) safe_malloc(inst->n_vertex * sizeof(int));
        cb_data->workspaces[i]->comp = (int *) safe_malloc(inst->n_vertex * sizeof(int));
        cb_data->workspaces[i]->index = (int *) safe_malloc(max_edges * sizeof(int));
        cb_data->workspaces[i]->value = (double *) safe_malloc(max_edges * sizeof(double));
        cb_data->workspaces[i]->rhs = (double *) safe_malloc(inst->n_vertex * sizeof(double));
        cb_data->workspaces[i]->sense = (char *) safe_malloc(inst->n_vertex * sizeof(char));
        cb_data->workspaces[i]->rmatbeg = (int *) safe_malloc(inst->n_vertex * sizeof(int));
    }

    CPXLONG contextmask = CPX_CALLBACKCONTEXT_CANDIDATE | CPX_CALLBACKCONTEXT_RELAXATION;
    if (CPXcallbacksetfunc(env, lp, contextmask, branch_and_cut_callback, cb_data)) {
        tsp_die(TSP_DEBUG_BASIC, 1, "Failed to set callback function.\n");
    }
}

void _free_callback_data(callback_data_t *cb_data) {
    for (int i = 0; i < cb_data->num_threads; i++) {
        free(cb_data->workspaces[i]->xstar);
        free(cb_data->workspaces[i]->succ);
        free(cb_data->workspaces[i]->comp);
        free(cb_data->workspaces[i]->index);
        free(cb_data->workspaces[i]->value);
        free(cb_data->workspaces[i]->rhs);
        free(cb_data->workspaces[i]->sense);
        free(cb_data->workspaces[i]->rmatbeg);
        free(cb_data->workspaces[i]);
    }
    free(cb_data->workspaces);
    free(cb_data->all_indices);
}

void sec_adder_callback(CPXCALLBACKCONTEXTptr context, tsp_instance_t* inst, int* comp, int ncomp, thread_workspace_t *workspace, CPXLONG contextid) {
    int current_nnz = 0;
    int num_cuts = 0;
    
    // We loop through every component found
    for (int k = 1; k <= ncomp; k++) {
        
        // Step 1: Calculate |S_k| (the cardinality of component k)
        int S_k = 0;
        for (int i = 0; i < inst->n_vertex; i++) {
            if (comp[i] == k) {
                S_k++;
            }
        }

        if (S_k < 3 || S_k > inst->n_vertex - 3) continue; // Skip too small or too large components (S_k > n-3 is covered by the complement)

        // Step 2: Build the constraint using the pre-allocated workspace arrays
        workspace->rmatbeg[num_cuts] = current_nnz;
        int row_nnz = 0;
        double lhs_val = 0.0;
        for (int i = 0; i < inst->n_vertex; i++) {
            if (comp[i] != k) continue; 
            
            for (int j = i + 1; j < inst->n_vertex; j++) { 
                if (comp[j] != k) continue; 
                
                int pos = xpos(i, j, inst);
                workspace->index[current_nnz] = pos; 
                workspace->value[current_nnz] = 1.0;              
                lhs_val += workspace->xstar[pos];
                current_nnz++;
                row_nnz++;
            }
        }

        if (row_nnz == 0) continue; // Should not happen if S_k >= 3

        // Step 3: Implement the Right-Hand Side (<= |S_k| - 1)
        double rhs_val = S_k - 1.0;
        if (lhs_val > rhs_val + 0.01) { // Only add if violated
            workspace->rhs[num_cuts] = rhs_val;
            workspace->sense[num_cuts] = 'L'; 
            num_cuts++;
        } else {
            // Roll back NNZ if not adding the cut
            current_nnz -= row_nnz;
        }
    }

    if (num_cuts == 0) return;

    // Step 4: Reject the candidate by injecting all SECs at once
    switch(contextid){
        case CPX_CALLBACKCONTEXT_CANDIDATE:
           CPXcallbackrejectcandidate(context, num_cuts, current_nnz, workspace->rhs, workspace->sense, workspace->rmatbeg, workspace->index, workspace->value);
            break;
        case CPX_CALLBACKCONTEXT_RELAXATION:
            CPXcallbackaddusercuts(context, num_cuts, current_nnz, workspace->rhs, workspace->sense, workspace->rmatbeg, workspace->index, workspace->value, NULL, NULL);
            break;
    }
    
}

int CPXPUBLIC branch_and_cut_callback(CPXCALLBACKCONTEXTptr context, CPXLONG contextid, void *cbhandle) {
    callback_data_t *cb_data = (callback_data_t *)cbhandle;
    tsp_instance_t *inst = cb_data->inst;

    // get thread id and dedicated memory for this thred
    int thread_id = 0;
    if (CPXcallbackgetinfoint(context, CPXCALLBACKINFO_THREADID, &thread_id)) {
        thread_id = 0;
    }
    if (thread_id < 0 || thread_id >= cb_data->num_threads) {
        thread_id = 0;
    }
    thread_workspace_t *my_workspace = cb_data->workspaces[thread_id];
    
    int ncols = cb_data->ncols;

    switch(contextid){
        case CPX_CALLBACKCONTEXT_CANDIDATE: {
            double objval;
            CPXcallbackgetcandidatepoint(context, my_workspace->xstar, 0, ncols - 1, &objval);
            int ncomp = 0;
            build_sol(my_workspace->xstar, inst, my_workspace->succ, my_workspace->comp, &ncomp);
            if (ncomp > 1) {
                sec_adder_callback(context, inst, my_workspace->comp, ncomp, my_workspace, contextid);
            }
            break;
        }
        case CPX_CALLBACKCONTEXT_RELAXATION: {
            double objval;
            CPXcallbackgetrelaxationpoint(context, my_workspace->xstar, 0, ncols - 1, &objval);
            // Skip highly fractional solutions — build_sol is unreliable on them
            double max_frac = 0.0;
            for (int i = 0; i < ncols; i++) {
                double frac = fabs(my_workspace->xstar[i] - round(my_workspace->xstar[i]));
                if (frac > max_frac) max_frac = frac;
            }
            if (max_frac > 0.1) break; // too fractional, skip
            int ncomp = 0;
            build_sol(my_workspace->xstar, inst, my_workspace->succ, my_workspace->comp, &ncomp);
            if (ncomp > 1) {
                sec_adder_callback(context, inst, my_workspace->comp, ncomp, my_workspace, contextid);

                //patch the heuristic, update the lowerbound
                tsp_solution_t heur = {0};
                patching_heuristic(inst, &heur, my_workspace->succ, my_workspace->comp, ncomp);

                if(is_time_expired(inst)){
                    free(heur.tour);
                    return 0;
                }
                
                // convert tour back to xstar format, reusing my_workspace->xstar
                memset(my_workspace->xstar, 0, ncols * sizeof(double));
                for (int i = 0; i < inst->n_vertex; i++) {
                    int from = heur.tour[i];
                    int to   = heur.tour[(i + 1) % inst->n_vertex];
                    my_workspace->xstar[xpos(from, to, inst)] = 1.0;
                }

                // need a pre-filled 0..ncols-1 index array — only extra field needed
                CPXcallbackpostheursoln(context, ncols, cb_data->all_indices, my_workspace->xstar, heur.cost, CPXCALLBACKSOLUTION_NOCHECK);

                free(heur.tour);
            }
            break;
        }
    }
    
    return 0; // 0 successfull callback, let CPLEX continue
}

void _add_CPX_mip_start(CPXENVptr env, CPXLPptr lp, tsp_instance_t *inst, tsp_solution_t *sol) {
    if (!sol || !sol->tour) return;

    int *mip_indices = (int *) safe_malloc(inst->n_vertex * sizeof(int));
    double *mip_values  = (double *) safe_malloc(inst->n_vertex * sizeof(double));

    for (int i = 0; i < inst->n_vertex; i++) {
        int from = sol->tour[i];
        int to   = sol->tour[(i + 1) % inst->n_vertex];
        mip_indices[i] = xpos(from, to, inst);
        mip_values[i]  = 1.0;
    }

    int beg = 0;
    int effort = CPX_MIPSTART_NOCHECK;
    if (CPXaddmipstarts(env, lp, 1, inst->n_vertex, &beg, mip_indices, mip_values, &effort, NULL)) {
        tsp_log(TSP_LOG_WARNING, "Failed to inject MIP warm start.\n");
    } else {
        tsp_log(TSP_LOG_INFO, "Warm start injected with cost: %lf\n", sol->cost);
    }

    free(mip_indices);
    free(mip_values);
}

void _set_CPX_hotstart(tsp_instance_t *inst, CPXENVptr env, CPXLPptr lp, int flag, double original_timelimit) {

    if(!flag) return; // no hotstart

    // Give heuristics a max of 10% of the total time budget
        double hotstart_budget = original_timelimit * 0.10;
        if (hotstart_budget < 5.0) hotstart_budget = 5.0; // Minimum for decent heuristic
        
        inst->timelimit_sec = hotstart_budget;
        tsp_log(TSP_LOG_INFO, "Hotstart budget set to: %.2lf seconds\n", inst->timelimit_sec);

        if (inst->optimal_solution.tour == NULL) {
            tsp_log(TSP_LOG_INFO, "Generating hotstart: Multistart Nearest Neighbor + 2-opt...\n");
            // nearest_neighbor_heuristic already performs multistart GRASP(k=1)
            nearest_neighbor_heuristic(inst, &inst->optimal_solution);
            
            if (!is_time_expired(inst)) {
                refining_heuristic_2opt(inst, &inst->optimal_solution);
            }
        }
        
        inst->timelimit_sec = original_timelimit; 

        check_tour(inst, &inst->optimal_solution); 

        _add_CPX_mip_start(env, lp, inst, &inst->optimal_solution);

}

int TSPoptDynamicBrancandCut(tsp_instance_t *inst, double * cost_lb, int hotstart) { 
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
    
    // Crucial for Branch & Cut with generic callbacks:
    CPXsetintparam(env, CPXPARAM_MIP_Strategy_Search, CPX_MIPSEARCH_TRADITIONAL); 
    CPXsetintparam(env, CPXPARAM_MIP_Strategy_CallbackReducedLP, CPX_OFF); 

    double original_timelimit = inst->timelimit_sec;
    _set_CPX_hotstart(inst, env, lp, hotstart, original_timelimit);

    // Set the Time Limit
    double current_time = (double)time(NULL);
    double delta_time = current_time - inst->start_time_sec;
    double residual_time = inst->timelimit_sec - delta_time;
    
    if (residual_time <= 1.0) residual_time = 1.0; // Failsafe
    CPXsetdblparam(env, CPX_PARAM_TILIM, residual_time);

    int num_threads = 0;
    CPXgetintparam(env, CPX_PARAM_THREADS, &num_threads);
    if (num_threads == 0) {
        CPXgetnumcores(env, &num_threads); 
    }
    CPXsetintparam(env, CPX_PARAM_THREADS, num_threads);
    int max_workspaces = 128; // Safe upper bound for CPLEX thread IDs

    // Allocate the Master Struct
    callback_data_t cb_data;
    cb_data.inst = inst;
    cb_data.num_threads = max_workspaces;
    cb_data.ncols = CPXgetnumcols(env, lp);
    cb_data.workspaces = (thread_workspace_t **) safe_malloc(max_workspaces * sizeof(thread_workspace_t *));

    // Dynamically allocate memory for each thread
    int ncols = cb_data.ncols;
    int max_edges = (inst->n_vertex * (inst->n_vertex - 1)) / 2; // Max size for SEC arrays
    cb_data.all_indices = (int *) safe_malloc(ncols * sizeof(int)); //needed for solution posting
    for (int j = 0; j < ncols; j++) cb_data.all_indices[j] = j;

    for (int i = 0; i < max_workspaces; i++) {
        cb_data.workspaces[i] = (thread_workspace_t *) safe_malloc(sizeof(thread_workspace_t));
        cb_data.workspaces[i]->thread_id = i;
        cb_data.workspaces[i]->xstar = (double *) safe_calloc(ncols, sizeof(double));
        cb_data.workspaces[i]->succ = (int *) safe_malloc(inst->n_vertex * sizeof(int));
        cb_data.workspaces[i]->comp = (int *) safe_malloc(inst->n_vertex * sizeof(int));
        cb_data.workspaces[i]->index = (int *) safe_malloc(max_edges * sizeof(int));
        cb_data.workspaces[i]->value = (double *) safe_malloc(max_edges * sizeof(double));
        cb_data.workspaces[i]->rhs = (double *) safe_malloc(inst->n_vertex * sizeof(double));
        cb_data.workspaces[i]->sense = (char *) safe_malloc(inst->n_vertex * sizeof(char));
        cb_data.workspaces[i]->rmatbeg = (int *) safe_malloc(inst->n_vertex * sizeof(int));
    }

    // 4. Attach the Callback
    // We tell CPLEX we want to be called for Candidate solutions
    CPXLONG contextmask = CPX_CALLBACKCONTEXT_CANDIDATE | CPX_CALLBACKCONTEXT_RELAXATION;
    if (CPXcallbacksetfunc(env, lp, contextmask, branch_and_cut_callback, &cb_data)) {
        tsp_die(TSP_DEBUG_BASIC, 1, "Failed to set callback function.\n");
    }

    // CPLEX will solve the entire tree. Every time it finds a subtour, 
    // it will pause the thread, trigger our callback, add the cut, and resume automatically!
    error = CPXmipopt(env, lp); 

    // frees of workspace
    for (int i = 0; i < cb_data.num_threads; i++) {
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
    free(cb_data.all_indices);

    int status = CPXgetstat(env, lp);
    ncols = CPXgetnumcols(env, lp);
    double *final_xstar = (double *) safe_calloc(ncols, sizeof(double));

    if (status == CPXMIP_TIME_LIM_FEAS || status == CPXMIP_TIME_LIM_INFEAS) {
        tsp_log(TSP_LOG_INFO, "Time limit reached.\n");
    } else if (status == CPXMIP_OPTIMAL) {
        tsp_log(TSP_LOG_INFO, "Optimal solution found!\n");
    }

    // Attempt to get the best valid solution found (if any)
    if (CPXgetx(env, lp, final_xstar, 0, ncols - 1) == 0) {
        // We have a solution! Let's build it.
        int *final_succ = (int *) safe_malloc(inst->n_vertex * sizeof(int));
        int *final_comp = (int *) safe_malloc(inst->n_vertex * sizeof(int));
        int final_ncomp = 0;
        
        build_sol(final_xstar, inst, final_succ, final_comp, &final_ncomp);
        
        if (final_ncomp == 1) {
            // Save to incumbent
            if (inst->optimal_solution.tour) free(inst->optimal_solution.tour);
            inst->optimal_solution.tour = (int *) safe_malloc(inst->n_vertex * sizeof(int));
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
            tsp_log(TSP_LOG_WARNING, "CPLEX returned a solution with %d components. Attempting patching...\n", final_ncomp);
            patching_heuristic(inst, &inst->optimal_solution, final_succ, final_comp, final_ncomp);
        }

        free(final_succ);
        free(final_comp);
    } else {
        tsp_log(TSP_LOG_WARNING, "No integer solution found.\n");
    }
    
    // Always get the best lower bound available
    double lb_val;
    if (CPXgetbestobjval(env, lp, &lb_val) == 0) {
        *cost_lb = (lb_val < CPX_INFBOUND) ? lb_val : PLUS_INF;
    } else {
        *cost_lb = PLUS_INF;
    }
    if (VERBOSE >= TSP_LOG_INFO) tsp_log(TSP_LOG_INFO, "Final Lower Bound: %lf\n", *cost_lb);
    
    free(final_xstar);
    CPXfreeprob(env, &lp);
    CPXcloseCPLEX(&env); 

    return 0;
}

int TSPoptBendersCycle(tsp_instance_t *inst, tsp_solution_t *solution, double* best_lb, int hotstart){
    tsp_die(TSP_DEBUG_BASIC, !inst || !inst->points , "Invalid input to TSPoptBendersCycle\n");
    tsp_log(TSP_LOG_RESULTS, "Starting Benders Cycle...\n");
    if(is_time_expired(inst)){
        *best_lb = PLUS_INF;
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
    CPXsetdblparam(env, CPX_PARAM_EPINT, 0.0); 
    
    double original_timelimit = inst->timelimit_sec;
    _set_CPX_hotstart(inst, env, lp, hotstart, original_timelimit);

    int ncols = CPXgetnumcols(env, lp);
    double *xstar = (double *) safe_malloc(ncols * sizeof(double));
    int *succ = (int *) safe_malloc(inst->n_vertex * sizeof(int));
    int *comp = (int *) safe_malloc(inst->n_vertex * sizeof(int));
    int *rmatbeg = (int *) safe_malloc(inst->n_vertex * sizeof(int));
    double *rhs = (double *) safe_malloc(inst->n_vertex * sizeof(double));
    char *sense = (char *) safe_malloc(inst->n_vertex * sizeof(char));
    int max_nz = inst->n_vertex * inst->n_vertex; 
    int *rmatind = (int *) safe_malloc(max_nz * sizeof(int));
    double *rmatval = (double *) safe_malloc(max_nz * sizeof(double));

    while (!is_time_expired(inst)) {
        double current_time = (double)time(NULL);
        double delta_time = current_time - inst->start_time_sec;
        double remaining = inst->timelimit_sec - delta_time;
        if (remaining <= EPSILON) remaining = EPSILON;
        CPXsetdblparam(env, CPX_PARAM_TILIM, remaining);

        error = CPXmipopt(env, lp);
        if (error) {
            tsp_log(TSP_LOG_WARNING, "CPXmipopt failed.\n");
            break;
        }

        int status = CPXgetstat(env, lp);
        if (status == CPXMIP_TIME_LIM_FEAS || status == CPXMIP_TIME_LIM_INFEAS) {
            tsp_log(TSP_LOG_INFO, "Time limit reached.\n");
            break;
        }

        if (CPXgetx(env, lp, xstar, 0, ncols - 1) != 0) {
            tsp_log(TSP_LOG_WARNING, "No integer solution found.\n");
            break;
        }

        int ncomp = 0;
        build_sol(xstar, inst, succ, comp, &ncomp);

        if (ncomp == 1) {
            tsp_log(TSP_LOG_INFO, "Optimal solution found!\n");
            
            if (solution->tour) free(solution->tour);
            solution->tour = (int *) safe_malloc(inst->n_vertex * sizeof(int));
            solution->n_vertex = inst->n_vertex;

            solution->tour[0] = 0;
            int idx = 0;
            for(int i = 1; i < inst->n_vertex; i++){
                solution->tour[i] = succ[idx];
                idx = succ[idx];
            }

            CPXgetobjval(env, lp, &solution->cost);
            tsp_log(TSP_LOG_RESULTS, "Final Tour Cost: %lf\n", solution->cost);
            break;
        }

        // Add Benders Cuts
        tsp_log(TSP_LOG_INFO, "Found %d subtours. Adding SECs...\n", ncomp);
        
        tsp_solution_t heur = {0};
        patching_heuristic(inst, &heur, succ, comp, ncomp);

        if (solution->tour == NULL || heur.cost < solution->cost) {
            tsp_log(TSP_LOG_INFO, "Patching heuristic found better solution (cost: %lf).\n", heur.cost);
            if (solution->tour == NULL) {
                solution->tour = (int *) safe_malloc(inst->n_vertex * sizeof(int));
                solution->n_vertex = inst->n_vertex;
            }
            for (int i = 0; i < inst->n_vertex; i++) {
                solution->tour[i] = heur.tour[i];
            }
            solution->cost = heur.cost;
        }

        _add_CPX_mip_start(env, lp, inst, &heur);

        free(heur.tour);

        int current_nnz = 0;
        int num_cuts = 0;
        
        for (int k = 1; k <= ncomp; k++) {
            rmatbeg[num_cuts] = current_nnz;
            rhs[num_cuts] = 2.0;
            sense[num_cuts] = 'G'; // Delta(S) >= 2

            for (int i = 0; i < inst->n_vertex; i++) {
                if (comp[i] == k) {
                    for (int j = 0; j < inst->n_vertex; j++) {
                        if (comp[j] != k) {
                            rmatind[current_nnz] = xpos(i, j, inst);
                            rmatval[current_nnz] = 1.0;
                            current_nnz++;
                        }
                    }
                }
            }
            num_cuts++;
        }

        if (num_cuts > 0) {
            if (CPXaddrows(env, lp, 0, num_cuts, current_nnz, rhs, sense, rmatbeg, rmatind, rmatval, NULL, NULL)) {
                tsp_die(TSP_DEBUG_BASIC, 1, "Error: CPXaddrows failed.\n");
            }
        }
    }

    double lb_val;
    if (CPXgetbestobjval(env, lp, &lb_val) == 0) {
        *best_lb = (lb_val < CPX_INFBOUND) ? lb_val : PLUS_INF;
    } else {
        *best_lb = PLUS_INF;
    }
    if (VERBOSE >= TSP_LOG_INFO) tsp_log(TSP_LOG_INFO, "Final Lower Bound: %lf\n", *best_lb);

    free(xstar);
    free(succ);
    free(comp);
    free(rmatbeg);
    free(rhs);
    free(sense);
    free(rmatind);
    free(rmatval);

    CPXfreeprob(env, &lp);
    CPXcloseCPLEX(&env);

    return 0;
}

typedef struct {
    int from;
    int to;
    double cost;
} edge_t;

int compare_edges(const void* a, const void* b) {
    edge_t* edgeA = (edge_t*)a;
    edge_t* edgeB = (edge_t*)b;
    if (edgeA->cost < edgeB->cost) return -1;
    if (edgeA->cost > edgeB->cost) return 1;
    return 0;
}

void hard_fixing(tsp_instance_t* inst, tsp_solution_t* solution, double p){
    tsp_die(TSP_DEBUG_BASIC, !inst || !inst->points || !solution || !solution->tour, "Invalid input to hard_fixing\n");
    tsp_log(TSP_LOG_INFO, "Starting Hard Fixing with p = %lf...\n", p);

    double initial_cost = solution->cost;
    int error;
    CPXENVptr env = CPXopenCPLEX(&error);
    if (error) tsp_die(TSP_DEBUG_BASIC, 1, "Error: CPXopenCPLEX() failed.\n");
    
    CPXLPptr lp = CPXcreateprob(env, &error, "TSP model"); 
    if (error) tsp_die(TSP_DEBUG_BASIC, 1, "Error: CPXcreateprob() failed.\n");

    build_model(inst, env, lp);

    CPXsetintparam(env, CPX_PARAM_SCRIND, (VERBOSE >= TSP_LOG_RESULTS) ? CPX_ON : CPX_OFF);
    CPXsetintparam(env, CPX_PARAM_RANDOMSEED, inst->seed);  
    CPXsetdblparam(env, CPX_PARAM_EPGAP, 0.0001);   
    CPXsetdblparam(env, CPX_PARAM_EPINT, 0.0);      

    // --- CALLBACK SETUP ---
    callback_data_t cb_data;
    _setup_callback_data(env, lp, inst, &cb_data);
    // --- END CALLBACK SETUP ---

    edge_t *edges = (edge_t *) safe_malloc(inst->n_vertex * sizeof(edge_t));
    int ncols = cb_data.ncols;
    int *fixed_indices = (int *) safe_malloc(inst->n_vertex * sizeof(int));
    char *lu = (char *) safe_malloc(inst->n_vertex * sizeof(char));
    double *bd = (double *) safe_malloc(inst->n_vertex * sizeof(double));
    double *x = (double *) safe_calloc(ncols, sizeof(double));
    int *temp_succ = (int *) safe_malloc(inst->n_vertex * sizeof(int));
    int *temp_comp = (int *) safe_malloc(inst->n_vertex * sizeof(int));

    srand(inst->seed);

    while(!is_time_expired(inst)){
        // 1. Sort edges in the current tour
        for (int i = 0; i < inst->n_vertex; i++) {
            edges[i].from = solution->tour[i];
            edges[i].to = solution->tour[(i + 1) % inst->n_vertex];
            edges[i].cost = dist(edges[i].from, edges[i].to, inst);
        }
        qsort(edges, inst->n_vertex, sizeof(edge_t), compare_edges);

        // 2. Set hotstart
        _add_CPX_mip_start(env, lp, inst, solution);

        // 3. Fix edges with probability 3/2 * p in the lowest 2/3 of the list
        int n_fixed = 0;
        int candidates = (2 * inst->n_vertex) / 3;
        double fixing_prob = 1.5 * p;

        for (int i = 0; i < candidates; i++) {
            if ((double)rand() / RAND_MAX < fixing_prob) {
                fixed_indices[n_fixed] = xpos(edges[i].from, edges[i].to, inst);
                lu[n_fixed] = 'L'; // Lower bound
                bd[n_fixed] = 1.0;
                n_fixed++;
            }
        }
        if (n_fixed > 0) {
            CPXchgbds(env, lp, n_fixed, fixed_indices, lu, bd);
        }

        // 4. Solve the model
        double remaining = inst->timelimit_sec - ((double)time(NULL) - inst->start_time_sec);
        if (remaining <= EPSILON) break;
        CPXsetdblparam(env, CPX_PARAM_TILIM, remaining / 10.0); // local time limit

        error = CPXmipopt(env, lp);
        if (!error) {
            double current_cost;
            if (CPXgetobjval(env, lp, &current_cost) == 0) {
                if (current_cost < solution->cost - EPSILON) {
                    tsp_log(TSP_LOG_INFO, "Hard Fixing found better solution! Cost: %lf (Improvement: %lf)\n", 
                            current_cost, solution->cost - current_cost);
                    solution->cost = current_cost;
                    if (CPXgetx(env, lp, x, 0, ncols - 1) == 0) {
                        int temp_ncomp = 0;
                        build_sol(x, inst, temp_succ, temp_comp, &temp_ncomp);
                        if (temp_ncomp == 1) {
                            int curr = 0;
                            for (int i = 0; i < inst->n_vertex; i++) {
                                solution->tour[i] = curr;
                                curr = temp_succ[curr];
                            }
                        }
                    }
                }
            }
        }

        // 5. Unset fixing constraints
        if (n_fixed > 0) {
            for (int i = 0; i < n_fixed; i++) bd[i] = 0.0;
            CPXchgbds(env, lp, n_fixed, fixed_indices, lu, bd);
        }
    }

    tsp_log(TSP_LOG_RESULTS, "Hard Fixing finished. Total improvement in cost: %lf\n", initial_cost - solution->cost);

    // Cleanup
    free(edges);
    free(fixed_indices);
    free(lu);
    free(bd);
    free(x);
    free(temp_succ);
    free(temp_comp);

    _free_callback_data(&cb_data);

    CPXfreeprob(env, &lp);
    CPXcloseCPLEX(&env);
}

void local_branching(tsp_instance_t* inst, tsp_solution_t* solution, int k, int step_size){
    tsp_die(TSP_DEBUG_BASIC, !inst || !inst->points || !solution || !solution->tour, "Invalid input to local_branching\n");
    tsp_log(TSP_LOG_INFO, "Starting Local Branching...\n");

    double remaining_time = inst->timelimit_sec - ((double)time(NULL) - inst->start_time_sec);
    double local_time_limit = remaining_time /10;

    //defining hyperparameters (found through performance profiling [TODO])
    //k = 20  :=k0
    //step_size = 5; 
    
    int error;
    CPXENVptr env = CPXopenCPLEX(&error);
    if (error) tsp_die(TSP_DEBUG_BASIC, 1, "Error: CPXopenCPLEX() failed.\n");
    
    CPXLPptr lp = CPXcreateprob(env, &error, "TSP model"); 
    if (error) tsp_die(TSP_DEBUG_BASIC, 1, "Error: CPXcreateprob() failed.\n");

    build_model(inst, env, lp);

    CPXsetintparam(env, CPX_PARAM_SCRIND, (VERBOSE >= TSP_LOG_RESULTS) ? CPX_ON : CPX_OFF);
    CPXsetintparam(env, CPX_PARAM_RANDOMSEED, inst->seed);  
    CPXsetdblparam(env, CPX_PARAM_EPGAP, 0.0001);   
    CPXsetdblparam(env, CPX_PARAM_EPINT, 0.0);      

    // --- CALLBACK SETUP ---
    callback_data_t cb_data;
    _setup_callback_data(env, lp, inst, &cb_data);
    // --- END CALLBACK SETUP ---

    int ncols = cb_data.ncols;
    int *rmatind = (int *) safe_malloc(inst->n_vertex * sizeof(int));
    double *rmatval = (double *) safe_malloc(inst->n_vertex * sizeof(double));
    double *x = (double *) safe_calloc(ncols, sizeof(double));
    double best_cost = solution->cost;
    double rhs;
    char *cname[1];
    cname[0] = (char *) safe_malloc(100 * sizeof(char));
    int *temp_succ = (int *) safe_malloc(inst->n_vertex * sizeof(int));
    int *temp_comp = (int *) safe_malloc(inst->n_vertex * sizeof(int));

    while(!is_time_expired(inst)){

        //adding hotstart with best current solution
        _add_CPX_mip_start(env, lp, inst, solution);

        rhs = (double)(inst->n_vertex - k); 

        //adding the LB contraint

        for (int i = 0; i < inst->n_vertex; i++) {
            int from = solution->tour[i];
            int to = solution->tour[(i + 1) % inst->n_vertex];
            
            rmatind[i] = xpos(from, to, inst); 
            rmatval[i] = 1.0;
        }

        char sense = 'G';             // 'G' means Greater than or equal (>=)
        int rmatbeg = 0;

        sprintf(cname[0], "local_branching_k%d", k);

        if (CPXaddrows(env, lp, 0, 1, inst->n_vertex, &rhs, &sense, &rmatbeg, rmatind, rmatval, NULL, cname)) {
            tsp_die(TSP_DEBUG_BASIC, 1, "Error: CPXaddrows failed.\n");
        }

        //setting time for local search
        double current_global_remaining = inst->timelimit_sec - ((double)time(NULL) - inst->start_time_sec);
        double actual_tilim = (local_time_limit < current_global_remaining) ? local_time_limit : current_global_remaining;
        int last_row_index = CPXgetnumrows(env, lp) -1;

        if (actual_tilim <= EPSILON) {
            if (CPXdelrows(env, lp, last_row_index, last_row_index)) { //delete the last added row before exiting
                tsp_log(TSP_LOG_WARNING, "Error: Failed to delete Local Branching constraint.\n");
            }
            break; // Out of time, exit the loop!
        }
        CPXsetdblparam(env, CPX_PARAM_TILIM, actual_tilim);

        error = CPXmipopt(env, lp);
        if (CPXgetx(env, lp, x, 0, ncols - 1) == 0){
            double current_cost;
            CPXgetobjval(env, lp, &current_cost);
            if(current_cost < best_cost - EPSILON){
                tsp_log(TSP_LOG_INFO, "LB found better solution! Cost: %lf\n", current_cost);
                best_cost = current_cost;
                solution->cost = current_cost;

                // UPDATE THE REFERENCE TOUR so the next neighborhood is centered here
                int temp_ncomp = 0;
                
                build_sol(x, inst, temp_succ, temp_comp, &temp_ncomp);
                
                if (temp_ncomp == 1) {
                    solution->tour[0] = 0;
                    int idx = 0;
                    for(int i = 1; i < inst->n_vertex; i++){
                        solution->tour[i] = temp_succ[idx];
                        idx = temp_succ[idx];
                    }
                }
            }
            else if(k+step_size<=50){//current solution has the same cost (it's my previous best solution) and k stays within the bounds
                k+=step_size;
            }
            
        }
        else if(k-step_size>=10){//we didn't find an integer solution in the timelimit and k stays within the bounds
            k-=step_size;   
        }

        //remove last row
        if (CPXdelrows(env, lp, last_row_index, last_row_index)) {
            tsp_log(TSP_LOG_WARNING, "Error: Failed to delete Local Branching constraint.\n");
        }
    }

    // --- CLEANUP ---
    _free_callback_data(&cb_data);
    
    free(temp_succ);
    free(temp_comp);  
    free(cname[0]);
    free(x);
    free(rmatval);
    free(rmatind);
    
    CPXfreeprob(env, &lp);
    CPXcloseCPLEX(&env);
}