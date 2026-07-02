#ifndef OR2_CONCORDE_H
#define OR2_CONCORDE_H

typedef int (*concorde_cut_callback_t)(double cut_value, int cut_count,
                                       const int *cut_nodes, void *user_data);

int concorde_violated_cuts(int node_count, int edge_count,
                           const int *edge_list, const double *capacities,
                           double cutoff, int max_cuts,
                           concorde_cut_callback_t callback, void *user_data,
                           int *cuts_found);

#endif
