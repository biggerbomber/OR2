/****************************************************************************/
/*                                                                          */
/*  Min-cut adapter derived from the CONCORDE TSP code.                     */
/*                                                                          */
/*  (c) Copyright 1995--1999 by David Applegate, Robert Bixby,              */
/*  Vasek Chvatal, and William Cook                                         */
/*                                                                          */
/*  Permission is granted for academic research use. For other uses,        */
/*  contact the authors for licensing options.                              */
/*                                                                          */
/*  Use at your own risk. No guarantees are made about this code.           */
/*                                                                          */
/****************************************************************************/

/*
 * This is a small, self-contained adaptation of Concorde's CUT/cut_st.c
 * push/relabel separator.  It deliberately exposes only the
 * operation needed by this project and does not depend on Concorde's global
 * data structures.  A fixed source is separated from every other vertex;
 * the minimum of those s-t cuts is an exact global minimum cut.
 */

#include "concorde.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FLOW_EPS 1e-10

typedef struct {
    int to;
    int next;
    double capacity;
} flow_arc_t;

typedef struct {
    int n;
    int arc_count;
    int *head;
    int *level;
    int *next_arc;
    int *queue;
    flow_arc_t *arcs;
} flow_graph_t;

static void free_graph(flow_graph_t *g) {
    free(g->head);
    free(g->level);
    free(g->next_arc);
    free(g->queue);
    free(g->arcs);
    memset(g, 0, sizeof(*g));
}

static int add_directed_arc(flow_graph_t *g, int from, int to, double cap) {
    int a = g->arc_count;
    g->arcs[a] = (flow_arc_t){to, g->head[from], cap};
    g->head[from] = a;
    g->arcs[a + 1] = (flow_arc_t){from, g->head[to], 0.0};
    g->head[to] = a + 1;
    g->arc_count += 2;
    return 0;
}

static int build_graph(flow_graph_t *g, int n, int m, const int *elist,
                       const double *capacity) {
    memset(g, 0, sizeof(*g));
    g->n = n;
    g->head = malloc((size_t)n * sizeof(*g->head));
    g->level = malloc((size_t)n * sizeof(*g->level));
    g->next_arc = malloc((size_t)n * sizeof(*g->next_arc));
    g->queue = malloc((size_t)n * sizeof(*g->queue));
    g->arcs = malloc((size_t)(4 * m) * sizeof(*g->arcs));
    if (!g->head || !g->level || !g->next_arc || !g->queue ||
        (m && !g->arcs)) {
        free_graph(g);
        return 1;
    }
    for (int i = 0; i < n; ++i) g->head[i] = -1;
    for (int e = 0; e < m; ++e) {
        int a = elist[2 * e];
        int b = elist[2 * e + 1];
        if (a < 0 || a >= n || b < 0 || b >= n || a == b ||
            !isfinite(capacity[e]) || capacity[e] < 0.0) {
            free_graph(g);
            return 1;
        }
        if (capacity[e] <= FLOW_EPS) continue;
        add_directed_arc(g, a, b, capacity[e]);
        add_directed_arc(g, b, a, capacity[e]);
    }
    return 0;
}

static double max_flow(flow_graph_t *g, int source, int sink) {
    double *excess = calloc((size_t)g->n, sizeof(*excess));
    unsigned char *active = calloc((size_t)g->n, 1);
    if (!excess || !active) {
        free(excess);
        free(active);
        return -1.0;
    }
    memset(g->level, 0, (size_t)g->n * sizeof(*g->level));
    memcpy(g->next_arc, g->head, (size_t)g->n * sizeof(*g->head));
    g->level[source] = g->n;

    int first = 0, last = 0;
    for (int a = g->head[source]; a >= 0; a = g->arcs[a].next) {
        double amount = g->arcs[a].capacity;
        if (amount <= FLOW_EPS) continue;
        int w = g->arcs[a].to;
        g->arcs[a].capacity = 0.0;
        g->arcs[a ^ 1].capacity += amount;
        excess[source] -= amount;
        excess[w] += amount;
        if (w != sink && w != source && !active[w]) {
            active[w] = 1;
            g->queue[last++ % g->n] = w;
        }
    }

    while (first < last) {
        int v = g->queue[first++ % g->n];
        active[v] = 0;
        while (excess[v] > FLOW_EPS) {
            int a = g->next_arc[v];
            if (a < 0) {
                int min_height = 2 * g->n;
                for (a = g->head[v]; a >= 0; a = g->arcs[a].next) {
                    if (g->arcs[a].capacity > FLOW_EPS &&
                        g->level[g->arcs[a].to] < min_height) {
                        min_height = g->level[g->arcs[a].to];
                    }
                }
                g->level[v] = min_height + 1;
                g->next_arc[v] = g->head[v];
                continue;
            }
            int w = g->arcs[a].to;
            if (g->arcs[a].capacity > FLOW_EPS &&
                g->level[v] == g->level[w] + 1) {
                double amount = excess[v] < g->arcs[a].capacity
                                    ? excess[v] : g->arcs[a].capacity;
                g->arcs[a].capacity -= amount;
                g->arcs[a ^ 1].capacity += amount;
                excess[v] -= amount;
                excess[w] += amount;
                if (w != source && w != sink && !active[w] &&
                    excess[w] > FLOW_EPS) {
                    active[w] = 1;
                    g->queue[last++ % g->n] = w;
                }
            } else {
                g->next_arc[v] = g->arcs[a].next;
            }
        }
        if (excess[v] > FLOW_EPS && !active[v]) {
            active[v] = 1;
            g->queue[last++ % g->n] = v;
        }
    }
    double value = excess[sink];
    free(excess);
    free(active);
    return value;
}

static int extract_sink_side(flow_graph_t *g, int source, int *nodes,
                             unsigned char *membership) {
    memset(membership, 0, (size_t)g->n);
    int first = 0, last = 0;
    g->queue[last++] = source;
    membership[source] = 1;
    while (first < last) {
        int v = g->queue[first++];
        for (int a = g->head[v]; a >= 0; a = g->arcs[a].next) {
            int w = g->arcs[a].to;
            if (!membership[w] && g->arcs[a].capacity > FLOW_EPS) {
                membership[w] = 1;
                g->queue[last++] = w;
            }
        }
    }
    int count = 0;
    for (int i = 0; i < g->n; ++i) {
        if (!membership[i]) nodes[count++] = i;
    }
    return count;
}

int concorde_violated_cuts(int node_count, int edge_count,
                           const int *edge_list, const double *capacities,
                           double cutoff, int max_cuts,
                           concorde_cut_callback_t callback, void *user_data,
                           int *cuts_found) {
    if (cuts_found) *cuts_found = 0;
    if (node_count < 2 || edge_count < 0 || !edge_list || !capacities ||
        cutoff < 0.0 || max_cuts < 0 || !callback) return 1;
    if (max_cuts == 0) return 0;

    int *nodes = malloc((size_t)node_count * sizeof(*nodes));
    unsigned char *membership = malloc((size_t)node_count);
    unsigned char *seen = calloc((size_t)max_cuts * node_count, 1);
    if (!nodes || !membership || !seen) {
        free(nodes); free(membership); free(seen);
        return 1;
    }

    int found = 0;
    for (int sink = 1; sink < node_count && found < max_cuts; ++sink) {
        flow_graph_t graph;
        if (build_graph(&graph, node_count, edge_count, edge_list,
                        capacities)) {
            free(nodes); free(membership); free(seen);
            return 1;
        }
        double value = max_flow(&graph, 0, sink);
        if (value < 0.0) {
            free_graph(&graph);
            free(nodes); free(membership); free(seen);
            return 1;
        }
        int count = extract_sink_side(&graph, 0, nodes, membership);
        free_graph(&graph);
        if (value >= cutoff || count == 0 || count == node_count) continue;

        int duplicate = 0;
        for (int c = 0; c < found && !duplicate; ++c) {
            duplicate = memcmp(seen + (size_t)c * node_count, membership,
                               (size_t)node_count) == 0;
        }
        if (duplicate) continue;
        memcpy(seen + (size_t)found * node_count, membership,
               (size_t)node_count);
        if (callback(value, count, nodes, user_data)) {
            free(nodes); free(membership); free(seen);
            return 1;
        }
        ++found;
    }
    if (cuts_found) *cuts_found = found;
    free(nodes);
    free(membership);
    free(seen);
    return 0;
}
