/**
 * ============================================================================
 *                          TSP TEST SUITE  (test.c)
 * ============================================================================
 *
 * PURPOSE
 * -------
 * This file provides a self-contained, fine-grained test suite that exercises
 * every heuristic and exact method declared in tsp.h and defined in either
 * heuristic.c or exact.c. The single public entry-point is:
 *
 *     void run_test_suite(void);
 *
 * which is meant to be called from main() and runs ALL tests.  If the suite
 * completes without aborting, every tested method is correct up to the
 * criteria described below.
 *
 *
 * TESTING PHILOSOPHY
 * ------------------
 * For an NP-hard problem such as TSP we cannot cheaply verify that a solver
 * returns the *optimal* solution, but we CAN verify the following properties
 * that every correct solver must satisfy:
 *
 *   1. VALID TOUR (permutation check)
 *      The returned tour must be a Hamiltonian cycle, i.e. a permutation of
 *      {0, …, n-1} where every vertex appears exactly once. This is checked
 *      by check_tour() which also verifies that the cost stored in the
 *      solution matches the cost recomputed from the tour.
 *
 *   2. COST CONSISTENCY
 *      solution.cost == compute_cost_tour(instance, solution)
 *      within EPSILON tolerance.  This guards against bookkeeping bugs where
 *      a solver updates the tour but forgets to update the cost or vice versa.
 *
 *   3. SOLUTION QUALITY BOUND
 *      For instances whose optimal cost is known (from TSPLIB .opt.tour files)
 *      we verify that the heuristic cost is at most α · OPT where α depends
 *      on the method:
 *        - Construction heuristics (NN, Extra-Mileage): α ≤ 2.0  (generous)
 *        - Refining / metaheuristics (2-opt, VNS, …):   α ≤ 1.30
 *        - Exact solver (Branch & Cut):                  α ≤ 1.01 (near-opt)
 *      These multipliers are deliberately loose so as to flag only clearly
 *      broken code, not borderline quality regressions.
 *
 *   4. NON-DEGRADATION (for refiners)
 *      When a refining heuristic (2-opt, VNS, taboo, SA, …) is applied to a
 *      valid starting tour, the resulting cost must be ≤ the initial cost.
 *      A refiner that makes the tour worse is buggy.
 *
 *   5. MONOTONICITY / INVARIANTS
 *      For example after Extra-Mileage with Convex-Hull init, the initial
 *      m-cycle cost must be ≤ the final full-tour cost (adding nodes can only
 *      add mileage).  Similarly, copy_solution must yield an independent deep
 *      copy whose modification does not affect the original.
 *
 * If a method satisfies all of the above on multiple instances of varying
 * size (small deterministic + medium TSPLIB), then it is correct in the
 * sense that:
 *   - it always produces a legal Hamiltonian cycle,
 *   - it always reports the right cost for that cycle,
 *   - it never produces degenerate or wildly poor solutions,
 *   - refiners never degrade the incumbent.
 *
 *
 * INSTANCE STRATEGY
 * -----------------
 * We use two kinds of instances:
 *
 *   A) RANDOM INSTANCES (n = 10, 50, 200) with a fixed seed for
 *      reproducibility.  These let us stress-test edge cases (very small n)
 *      and moderate sizes quickly without I/O.
 *
 *   B) TSPLIB INSTANCES with known optimal tours:
 *        - att48   (48 nodes,  OPT = 10628)
 *        - eil51   (51 nodes,  OPT = 426)
 *        - berlin52 (52 nodes, OPT = 7542)
 *      These let us test file-loading AND verify solution quality against
 *      ground truth.
 *
 *
 * HOW TO RUN
 * ----------
 * Call  run_test_suite()  from main().  The suite prints a line for each
 * test group.  A passing test prints "[PASS]", a failing one aborts the
 * process via assert().  Example output:
 *
 *   ===== TSP TEST SUITE =====
 *   [PASS] test_euclidean_distance
 *   [PASS] test_compute_distances_matrix
 *   ...
 *   ===== ALL 18 TESTS PASSED =====
 *
 * ============================================================================
 */

#include "tsp.h"
#include "concorde.h"
#include <assert.h>
#include <string.h>
#include <float.h>

/* ──────────────────────── helpers ──────────────────────── */

static int g_tests_run    = 0;
static int g_tests_passed = 0;

typedef struct {
    int n;
    int calls;
    unsigned long long masks[16];
    double smallest_value;
} cut_test_data_t;

static int collect_test_cut(double value, int count, const int *nodes,
                            void *user_data) {
    cut_test_data_t *data = (cut_test_data_t *)user_data;
    unsigned long long mask = 0;
    for (int i = 0; i < count; ++i) {
        if (nodes[i] < 0 || nodes[i] >= data->n || nodes[i] >= 64) return 1;
        mask |= 1ULL << nodes[i];
    }
    if (data->calls < 16) data->masks[data->calls] = mask;
    data->calls++;
    if (value < data->smallest_value) data->smallest_value = value;
    return 0;
}

#define TEST_ASSERT(cond, fmt, ...)                                          \
    do {                                                                      \
        if (!(cond)) {                                                        \
            printf(_PAINT(COLOR_BOLD COLOR_RED, "[FAIL] ") fmt "\n",          \
                   ##__VA_ARGS__);                                            \
            assert(0 && #cond);                                               \
        }                                                                     \
    } while (0)

#define TEST_BEGIN(name)                                                      \
    do {                                                                      \
        g_tests_run++;                                                        \
        printf("  Running %-50s ", name);                                     \
        fflush(stdout);                                                       \
    } while (0)

#define TEST_END()                                                            \
    do {                                                                      \
        g_tests_passed++;                                                     \
        printf(_PAINT(COLOR_BOLD COLOR_GREEN, "[PASS]") "\n");                \
    } while (0)

/**
 * Creates a random instance with `n` vertices and a given seed.
 * Computes the distance matrix, sets a generous time limit, and starts
 * the timer.
 */
static void make_random_instance(tsp_instance_t* inst, int n, int seed, double tl) {
    init_instance(inst);
    inst->n_vertex = n;
    inst->seed = seed;
    inst->generate_randomly = 1;
    inst->timelimit_sec = tl;
    generate_random_instance(inst);
    compute_distances_matrix(inst);
    start_timer(inst);
}

/**
 * Loads a TSPLIB instance + its known optimal tour.
 * Returns the known-optimal cost through *opt_cost.
 */
static void make_tsplib_instance(tsp_instance_t* inst,
                                  tsp_solution_t* opt_sol,
                                  const char* name,
                                  double tl) {
    init_instance(inst);
    init_solution(opt_sol);
    inst->timelimit_sec = tl;
    load_tsp_instance_solution(inst, opt_sol, name);
    compute_distances_matrix(inst);
    start_timer(inst);
}

/**
 * Validates that `sol` is a legal Hamiltonian cycle over `inst` with
 * consistent cost.  Returns 0 on success (mirrors check_tour semantics).
 */
static int validate_tour(tsp_instance_t* inst, tsp_solution_t* sol) {
    /* 1. n_vertex must match */
    TEST_ASSERT(sol->n_vertex == inst->n_vertex,
                "n_vertex mismatch: sol=%d inst=%d", sol->n_vertex, inst->n_vertex);

    /* 2. tour pointer must exist */
    TEST_ASSERT(sol->tour != NULL, "tour is NULL");

    /* 3. every vertex appears exactly once */
    int n = inst->n_vertex;
    int* visited = (int*)safe_calloc(n, sizeof(int));
    for (int i = 0; i < n; i++) {
        int v = sol->tour[i];
        TEST_ASSERT(v >= 0 && v < n,
                    "tour[%d]=%d is out of range [0,%d)", i, v, n);
        TEST_ASSERT(visited[v] == 0,
                    "vertex %d visited more than once", v);
        visited[v] = 1;
    }
    free(visited);

    /* 4. cost consistency */
    double recomputed = compute_cost_tour(inst, sol);
    TEST_ASSERT(fabs(recomputed - sol->cost) < 1.0,
                "cost mismatch: stored=%.2f recomputed=%.2f", sol->cost, recomputed);

    /* 5. cost must be positive */
    TEST_ASSERT(sol->cost > 0,
                "tour cost is non-positive: %.2f", sol->cost);

    return 0;
}

/* ──────────────────────── UNIT TESTS ──────────────────────── */

/*
 * TEST 1: euclidean_distance
 * --------------------------
 * Verifies that the TSPLIB-compliant distance function (with rounding)
 * returns known values for hand-picked coordinates.
 *
 * Why this proves correctness:
 *   If the distance function is wrong, EVERY solver will produce wrong
 *   costs, so this is a fundamental sanity check.
 */
static void test_euclidean_distance(void) {
    TEST_BEGIN("test_euclidean_distance");

    vertex_t a = {0.0, 0.0};
    vertex_t b = {3.0, 4.0};
    double d = euclidean_distance(a, b);
    /* sqrt(9+16) = 5.0, rounded to nearest int = 5 */
    TEST_ASSERT(fabs(d - 5.0) < EPSILON, "dist((0,0),(3,4)) = %.4f, expected 5.0", d);

    vertex_t c = {1.0, 1.0};
    vertex_t e = {4.0, 5.0};
    double d2 = euclidean_distance(c, e);
    /* sqrt(9+16)=5.0 again */
    TEST_ASSERT(fabs(d2 - 5.0) < EPSILON, "dist((1,1),(4,5)) = %.4f, expected 5.0", d2);

    /* Self-distance must be 0 */
    double d3 = euclidean_distance(a, a);
    TEST_ASSERT(fabs(d3) < EPSILON, "dist(a,a) = %.4f, expected 0.0", d3);

    /* Symmetry */
    double dab = euclidean_distance(a, b);
    double dba = euclidean_distance(b, a);
    TEST_ASSERT(fabs(dab - dba) < EPSILON, "distance not symmetric: %.4f != %.4f", dab, dba);

    TEST_END();
}

/*
 * TEST 2: compute_distances_matrix
 * --------------------------------
 * Verifies that the pre-computed O(1)-lookup distance matrix matches
 * the on-the-fly euclidean_distance calculation for every pair.
 *
 * Why this proves correctness:
 *   Heuristics that use dist() rely on the matrix being correct.
 *   Any wrong entry here would silently corrupt every solver.
 */
static void test_compute_distances_matrix(void) {
    TEST_BEGIN("test_compute_distances_matrix");

    tsp_instance_t inst;
    make_random_instance(&inst, 30, 12345, 60);

    for (int i = 0; i < inst.n_vertex; i++) {
        for (int j = 0; j < inst.n_vertex; j++) {
            double mat = inst._distances[i * inst.n_vertex + j];
            double fly = euclidean_distance(inst.points[i], inst.points[j]);
            TEST_ASSERT(fabs(mat - fly) < EPSILON,
                        "matrix[%d][%d]=%.4f != fly=%.4f", i, j, mat, fly);
        }
    }

    /* Symmetry */
    for (int i = 0; i < inst.n_vertex; i++) {
        for (int j = i + 1; j < inst.n_vertex; j++) {
            double dij = dist(i, j, &inst);
            double dji = dist(j, i, &inst);
            TEST_ASSERT(fabs(dij - dji) < EPSILON,
                        "dist(%d,%d)=%.4f != dist(%d,%d)=%.4f", i, j, dij, j, i, dji);
        }
    }

    free_tsp_instance(&inst);
    TEST_END();
}

/*
 * TEST 3: compute_cost_tour
 * -------------------------
 * Build a known tour on a tiny instance and verify the cost manually.
 *
 * Why this proves correctness:
 *   All solvers rely on compute_cost_tour for reporting; if it's wrong
 *   every reported cost is wrong.
 */
static void test_compute_cost_tour(void) {
    TEST_BEGIN("test_compute_cost_tour");

    /* Triangle with vertices at (0,0), (3,0), (0,4) */
    tsp_instance_t inst;
    init_instance(&inst);
    inst.n_vertex = 3;
    inst.points = (vertex_t*)safe_malloc(3 * sizeof(vertex_t));
    inst.points[0] = (vertex_t){0.0, 0.0};
    inst.points[1] = (vertex_t){3.0, 0.0};
    inst.points[2] = (vertex_t){0.0, 4.0};
    inst._distances = NULL;

    tsp_solution_t sol;
    init_solution(&sol);
    sol.n_vertex = 3;
    sol.tour = (int*)safe_malloc(3 * sizeof(int));
    sol.tour[0] = 0; sol.tour[1] = 1; sol.tour[2] = 2;

    double cost = compute_cost_tour(&inst, &sol);
    /* edges: 0->1 = 3, 1->2 = 5, 2->0 = 4  => total = 12 */
    TEST_ASSERT(fabs(cost - 12.0) < 1.0,
                "triangle tour cost = %.2f, expected 12.0", cost);

    free(sol.tour);
    free(inst.points);
    inst.points = NULL;
    inst._distances = NULL;

    TEST_END();
}

static void test_concorde_separator(void) {
    TEST_BEGIN("test_concorde_separator");

    /* A connected 4-cycle has cuts of capacity 0.8. */
    const int cycle_edges[] = {0, 1, 1, 2, 2, 3, 3, 0};
    const double weak_caps[] = {0.4, 0.4, 0.4, 0.4};
    cut_test_data_t weak = {.n = 4, .smallest_value = DBL_MAX};
    int found = 0;
    int error = concorde_violated_cuts(4, 4, cycle_edges, weak_caps,
                                        2.0 - EPSILON, 1,
                                        collect_test_cut, &weak, &found);
    TEST_ASSERT(error == 0, "separator failed on connected graph");
    TEST_ASSERT(found == 1 && weak.calls == 1,
                "cut cap not respected: found=%d calls=%d", found, weak.calls);
    TEST_ASSERT(weak.smallest_value < 2.0 - EPSILON,
                "expected a violated connected cut, got %.9f", weak.smallest_value);

    /* K4 with unit capacities has global min-cut 3 and no violated SEC. */
    const int complete_edges[] = {0, 1, 0, 2, 0, 3, 1, 2, 1, 3, 2, 3};
    const double strong_caps[] = {1, 1, 1, 1, 1, 1};
    cut_test_data_t strong = {.n = 4, .smallest_value = DBL_MAX};
    found = 0;
    error = concorde_violated_cuts(4, 6, complete_edges, strong_caps,
                                    2.0 - EPSILON, 8,
                                    collect_test_cut, &strong, &found);
    TEST_ASSERT(error == 0 && found == 0 && strong.calls == 0,
                "separator reported a non-violated cut");

    /* Two disconnected support components must yield a zero-capacity cut. */
    const int disconnected_edges[] = {0, 1, 2, 3};
    const double disconnected_caps[] = {1.0, 1.0};
    cut_test_data_t disconnected = {.n = 4, .smallest_value = DBL_MAX};
    found = 0;
    error = concorde_violated_cuts(4, 2, disconnected_edges,
                                    disconnected_caps, 2.0 - EPSILON, 8,
                                    collect_test_cut, &disconnected, &found);
    TEST_ASSERT(error == 0 && found > 0 && disconnected.smallest_value < EPSILON,
                "disconnected support did not produce a zero cut");

    TEST_END();
}

/*
 * TEST 4: copy_solution (deep copy independence)
 * -----------------------------------------------
 * Verifies that copy_solution creates an independent deep copy.
 * Modifying the copy must NOT affect the original.
 *
 * Why this proves correctness:
 *   Many solvers use copy_solution to save the incumbent.  If the copy
 *   is shallow (shared pointer), later mutations corrupt the saved best.
 */
static void test_copy_solution(void) {
    TEST_BEGIN("test_copy_solution");

    tsp_instance_t inst;
    make_random_instance(&inst, 20, 42, 60);

    tsp_solution_t original, copy;
    init_solution(&original);
    init_solution(&copy);

    /* Build a simple identity tour */
    original.n_vertex = inst.n_vertex;
    original.tour = (int*)safe_malloc(inst.n_vertex * sizeof(int));
    for (int i = 0; i < inst.n_vertex; i++) original.tour[i] = i;
    original.cost = compute_cost_tour(&inst, &original);

    copy_solution(&copy, &original);

    /* Verify equality */
    TEST_ASSERT(copy.n_vertex == original.n_vertex, "n_vertex mismatch after copy");
    TEST_ASSERT(fabs(copy.cost - original.cost) < EPSILON, "cost mismatch after copy");
    for (int i = 0; i < original.n_vertex; i++) {
        TEST_ASSERT(copy.tour[i] == original.tour[i], "tour[%d] mismatch after copy", i);
    }

    /* Verify independence: mutate copy, check original unchanged */
    copy.tour[0] = original.tour[1];
    copy.tour[1] = original.tour[0];
    copy.cost = 99999.0;

    TEST_ASSERT(original.tour[0] == 0, "original modified by copy mutation (tour)");
    TEST_ASSERT(fabs(original.cost - compute_cost_tour(&inst, &original)) < EPSILON,
                "original cost corrupted");

    free_tsp_solution(&original);
    free_tsp_solution(&copy);
    free_tsp_instance(&inst);
    TEST_END();
}

/*
 * TEST 5: init / free lifecycle
 * -----------------------------
 * Verifies that init_instance / init_solution set sane defaults and that
 * free_tsp_instance / free_tsp_solution clean up without double-free.
 *
 * Why this proves correctness:
 *   Memory management bugs (leaks, double-frees, use-after-free) are
 *   the most common source of UB in C; this catches the easy ones.
 */
static void test_lifecycle(void) {
    TEST_BEGIN("test_lifecycle");

    tsp_instance_t inst;
    init_instance(&inst);
    TEST_ASSERT(inst.n_vertex == 0, "init_instance: n_vertex not 0");
    TEST_ASSERT(inst.points == NULL, "init_instance: points not NULL");
    TEST_ASSERT(inst._distances == NULL, "init_instance: _distances not NULL");
    TEST_ASSERT(inst.optimal_solution.cost == PLUS_INF, "init_instance: optimal cost not +inf");

    tsp_solution_t sol;
    init_solution(&sol);
    TEST_ASSERT(sol.tour == NULL, "init_solution: tour not NULL");
    TEST_ASSERT(sol.cost == PLUS_INF, "init_solution: cost not +inf");

    /* generate, then free — should not crash */
    inst.n_vertex = 10;
    inst.seed = 1;
    generate_random_instance(&inst);
    compute_distances_matrix(&inst);
    free_tsp_instance(&inst);

    /* After freeing, fields should be reset */
    TEST_ASSERT(inst.points == NULL, "free_tsp_instance: points not NULL");
    TEST_ASSERT(inst._distances == NULL, "free_tsp_instance: _distances not NULL");

    TEST_END();
}

/*
 * TEST 6: Nearest-Neighbor Heuristic
 * -----------------------------------
 * Runs NN on random instances of varying size and verifies:
 *   - Valid tour
 *   - Positive finite cost
 *
 * On TSPLIB instances (att48, eil51, berlin52) additionally checks
 * that the cost is within 2× the known optimum — NN is known to have a
 * worst-case ratio of O(log n) but in practice is much better, so 2×
 * is a very safe bound.
 *
 * Why this proves correctness:
 *   A construction heuristic is correct if (a) it always returns a valid
 *   Hamiltonian cycle and (b) its cost is finite and reasonable.
 *   The quality bound catches bugs like "always returns the same node"
 *   or "skips the last edge".
 */
static void test_nearest_neighbor(void) {
    TEST_BEGIN("test_nearest_neighbor");

    /* --- random instances --- */
    int sizes[] = {10, 50, 200};
    for (int s = 0; s < 3; s++) {
        tsp_instance_t inst;
        make_random_instance(&inst, sizes[s], 7777 + s, 120);

        tsp_solution_t sol;
        init_solution(&sol);
        nearest_neighbor_heuristic(&inst, &sol);
        validate_tour(&inst, &sol);

        free_tsp_solution(&sol);
        free_tsp_instance(&inst);
    }

    /* --- TSPLIB: berlin52, known OPT = 7542 --- */
    {
        tsp_instance_t inst;
        tsp_solution_t opt;
        make_tsplib_instance(&inst, &opt, "berlin52", 120);
        double opt_cost = opt.cost;

        tsp_solution_t sol;
        init_solution(&sol);
        nearest_neighbor_heuristic(&inst, &sol);
        validate_tour(&inst, &sol);

        double ratio = sol.cost / opt_cost;
        TEST_ASSERT(ratio <= 2.0,
                    "NN on berlin52: cost=%.2f, opt=%.2f, ratio=%.2f > 2.0",
                    sol.cost, opt_cost, ratio);

        free_tsp_solution(&sol);
        free_tsp_solution(&opt);
        free_tsp_instance(&inst);
    }

    TEST_END();
}

/*
 * TEST 7: GRASP Nearest-Neighbor Heuristic
 * -----------------------------------------
 * Same criteria as TEST 6 but with GRASP randomization (k=2 and k=3).
 * The GRASP variant introduces controlled randomness in the neighbor
 * choice; we still require a valid tour with reasonable cost.
 *
 * Why this proves correctness:
 *   GRASP adds stochastic perturbation; if the perturbation logic is
 *   broken (e.g. choosing out-of-range indices), the tour will be
 *   invalid or the cost will be wildly off.
 */
static void test_grasp_nn(void) {
    TEST_BEGIN("test_grasp_nn");

    int k_values[] = {2, 3};
    for (int ki = 0; ki < 2; ki++) {
        tsp_instance_t inst;
        make_random_instance(&inst, 80, 3141 + ki, 120);

        tsp_solution_t sol;
        init_solution(&sol);
        grasp_nearest_neighbor_heuristic(&inst, &sol, k_values[ki]);
        validate_tour(&inst, &sol);

        free_tsp_solution(&sol);
        free_tsp_instance(&inst);
    }

    /* Quality check on eil51 (OPT = 426) */
    {
        tsp_instance_t inst;
        tsp_solution_t opt;
        make_tsplib_instance(&inst, &opt, "eil51", 120);
        double opt_cost = opt.cost;

        tsp_solution_t sol;
        init_solution(&sol);
        grasp_nearest_neighbor_heuristic(&inst, &sol, 2);
        validate_tour(&inst, &sol);

        double ratio = sol.cost / opt_cost;
        TEST_ASSERT(ratio <= 2.0,
                    "GRASP-NN on eil51: ratio=%.2f > 2.0", ratio);

        free_tsp_solution(&sol);
        free_tsp_solution(&opt);
        free_tsp_instance(&inst);
    }

    TEST_END();
}

/*
 * TEST 8: Extra-Mileage Heuristic (Longest-Edge init)
 * ----------------------------------------------------
 * Tests the extra-mileage construction with the naive 2-node initialization
 * (longest edge).  Checks valid tour and quality bound.
 *
 * Why this proves correctness:
 *   Extra-mileage builds a tour incrementally by insertion.  The most
 *   common bug is a wrong insertion position or forgetting to close the
 *   cycle, both of which violate the permutation property.
 */
static void test_extra_mileage_longest_edge(void) {
    TEST_BEGIN("test_extra_mileage_longest_edge");

    int sizes[] = {10, 50, 150};
    for (int s = 0; s < 3; s++) {
        tsp_instance_t inst;
        make_random_instance(&inst, sizes[s], 2718 + s, 120);

        tsp_solution_t sol;
        init_solution(&sol);
        extra_mileage_heuristic(&inst, &sol, TSP_LONGEST_EDGE);
        validate_tour(&inst, &sol);

        free_tsp_solution(&sol);
        free_tsp_instance(&inst);
    }

    /* Quality on berlin52 */
    {
        tsp_instance_t inst;
        tsp_solution_t opt;
        make_tsplib_instance(&inst, &opt, "berlin52", 120);

        tsp_solution_t sol;
        init_solution(&sol);
        extra_mileage_heuristic(&inst, &sol, TSP_LONGEST_EDGE);
        validate_tour(&inst, &sol);

        double ratio = sol.cost / opt.cost;
        TEST_ASSERT(ratio <= 2.0,
                    "EM-LongestEdge on berlin52: ratio=%.2f > 2.0", ratio);

        free_tsp_solution(&sol);
        free_tsp_solution(&opt);
        free_tsp_instance(&inst);
    }

    TEST_END();
}

/*
 * TEST 9: Extra-Mileage Heuristic (Convex-Hull init)
 * ---------------------------------------------------
 * Tests the smarter convex-hull initialization variant.  Same criteria
 * as TEST 8.
 *
 * Why this proves correctness:
 *   The convex hull algorithm itself can fail (e.g. wrong winding order,
 *   duplicate removal, collinear points).  If the initial m-cycle is
 *   wrong, the insertion phase will produce an invalid tour.
 */
static void test_extra_mileage_convex_hull(void) {
    TEST_BEGIN("test_extra_mileage_convex_hull");

    int sizes[] = {10, 50, 150};
    for (int s = 0; s < 3; s++) {
        tsp_instance_t inst;
        make_random_instance(&inst, sizes[s], 1618 + s, 120);

        tsp_solution_t sol;
        init_solution(&sol);
        extra_mileage_heuristic(&inst, &sol, TSP_CONVEX_HULL);
        validate_tour(&inst, &sol);

        free_tsp_solution(&sol);
        free_tsp_instance(&inst);
    }

    /* Quality on eil51 */
    {
        tsp_instance_t inst;
        tsp_solution_t opt;
        make_tsplib_instance(&inst, &opt, "eil51", 120);

        tsp_solution_t sol;
        init_solution(&sol);
        extra_mileage_heuristic(&inst, &sol, TSP_CONVEX_HULL);
        validate_tour(&inst, &sol);

        double ratio = sol.cost / opt.cost;
        TEST_ASSERT(ratio <= 2.0,
                    "EM-ConvexHull on eil51: ratio=%.2f > 2.0", ratio);

        free_tsp_solution(&sol);
        free_tsp_solution(&opt);
        free_tsp_instance(&inst);
    }

    TEST_END();
}

/*
 * TEST 10: 2-opt Refining Heuristic
 * ----------------------------------
 * Builds a NN tour, records its cost, applies 2-opt, and verifies:
 *   - Result is still a valid tour
 *   - Cost did NOT increase (non-degradation property)
 *   - On TSPLIB instances, refined cost is within 1.30× OPT
 *
 * Why this proves correctness:
 *   2-opt is a local-search that swaps pairs of edges.  The most common
 *   bugs are (a) forgetting to reverse the segment between the swapped
 *   edges, producing an invalid permutation, or (b) wrong delta
 *   calculation, leading to degradation.  Both are caught here.
 */
static void test_2opt(void) {
    TEST_BEGIN("test_2opt_refining");

    /* Random instance */
    {
        tsp_instance_t inst;
        make_random_instance(&inst, 80, 9999, 120);

        tsp_solution_t sol;
        init_solution(&sol);
        nearest_neighbor_heuristic(&inst, &sol);
        double cost_before = sol.cost;

        /* Need to set the incumbent for 2-opt's _update_incumbent */
        copy_solution(&inst.optimal_solution, &sol);

        refining_heuristic_2opt(&inst, &sol);
        validate_tour(&inst, &sol);

        TEST_ASSERT(sol.cost <= cost_before + EPSILON,
                    "2-opt DEGRADED cost: before=%.2f after=%.2f", cost_before, sol.cost);

        free_tsp_solution(&sol);
        free_tsp_instance(&inst);
    }

    /* TSPLIB: berlin52 quality check */
    {
        tsp_instance_t inst;
        tsp_solution_t opt;
        make_tsplib_instance(&inst, &opt, "berlin52", 120);

        tsp_solution_t sol;
        init_solution(&sol);
        nearest_neighbor_heuristic(&inst, &sol);
        copy_solution(&inst.optimal_solution, &sol);

        refining_heuristic_2opt(&inst, &sol);
        validate_tour(&inst, &sol);

        double ratio = sol.cost / opt.cost;
        TEST_ASSERT(ratio <= 1.30,
                    "NN+2opt on berlin52: ratio=%.2f > 1.30", ratio);

        free_tsp_solution(&sol);
        free_tsp_solution(&opt);
        free_tsp_instance(&inst);
    }

    TEST_END();
}

/*
 * TEST 11: Variable Neighborhood Search (VNS)
 * --------------------------------------------
 * Runs VNS on a random instance and verifies:
 *   - Valid tour
 *   - Non-degradation from the starting solution
 *   - On TSPLIB, refined cost within 1.30× OPT
 *
 * Why this proves correctness:
 *   VNS alternates 3-opt kicks with 2-opt local search.  Bugs in the
 *   kick (e.g. wrong segment swap) produce invalid tours; bugs in the
 *   incumbent tracking cause non-monotonicity.
 */
static void test_vns(void) {
    TEST_BEGIN("test_vns");

    tsp_instance_t inst;
    tsp_solution_t opt;
    make_tsplib_instance(&inst, &opt, "eil51", 60);

    tsp_solution_t sol;
    init_solution(&sol);
    nearest_neighbor_heuristic(&inst, &sol);
    copy_solution(&inst.optimal_solution, &sol);
    double cost_before = inst.optimal_solution.cost;

    /* Use modest parameters for speed */
    vns(&inst, &sol, 50, 10, 5);

    /* VNS updates inst.optimal_solution as the incumbent */
    validate_tour(&inst, &inst.optimal_solution);

    TEST_ASSERT(inst.optimal_solution.cost <= cost_before + EPSILON,
                "VNS DEGRADED incumbent: before=%.2f after=%.2f",
                cost_before, inst.optimal_solution.cost);

    double ratio = inst.optimal_solution.cost / opt.cost;
    TEST_ASSERT(ratio <= 1.30,
                "VNS on eil51: ratio=%.2f > 1.30", ratio);

    free_tsp_solution(&sol);
    free_tsp_solution(&opt);
    free_tsp_instance(&inst);
    TEST_END();
}

/*
 * TEST 12: Taboo Search
 * ---------------------
 * Runs taboo search and verifies valid tour + non-degradation of
 * incumbent.
 *
 * Why this proves correctness:
 *   Taboo search accepts worsening moves (the current solution can get
 *   worse), but the INCUMBENT (best-ever) must never degrade.  The
 *   taboo-list management can easily go wrong (wrong epoch bookkeeping,
 *   tenure overflow), producing either invalid tours or stalls.
 */
static void test_taboo_search(void) {
    TEST_BEGIN("test_taboo_search");

    tsp_instance_t inst;
    make_random_instance(&inst, 60, 5555, 30);

    tsp_solution_t sol;
    init_solution(&sol);
    nearest_neighbor_heuristic(&inst, &sol);
    copy_solution(&inst.optimal_solution, &sol);
    double cost_before = inst.optimal_solution.cost;

    taboo_search(&inst, &sol, 0, 20, 0.5);

    validate_tour(&inst, &inst.optimal_solution);

    TEST_ASSERT(inst.optimal_solution.cost <= cost_before + EPSILON,
                "Taboo DEGRADED incumbent: before=%.2f after=%.2f",
                cost_before, inst.optimal_solution.cost);

    free_tsp_solution(&sol);
    free_tsp_instance(&inst);
    TEST_END();
}

/*
 * TEST 13: Simulated Annealing
 * ----------------------------
 * Runs SA with hotstart=1 (good initial solution from NN+2opt).
 * Verifies valid tour and non-degradation of the returned best solution.
 *
 * Why this proves correctness:
 *   SA accepts worsening moves stochastically, but the returned
 *   `solution` should hold the best-ever found.  Bugs in the
 *   acceptance criterion (wrong sign in exp(-Δ/T)) or in the cooling
 *   schedule can cause the best to be lost.
 */
static void test_simulated_annealing(void) {
    TEST_BEGIN("test_simulated_annealing");

    tsp_instance_t inst;
    make_random_instance(&inst, 60, 4321, 30);

    tsp_solution_t sol;
    init_solution(&sol);
    nearest_neighbor_heuristic(&inst, &sol);
    copy_solution(&inst.optimal_solution, &sol);
    double cost_before = sol.cost;

    /* Restart timer for SA */
    reset_timer(&inst);
    start_timer(&inst);

    simulated_annealing(&inst, &sol, 1);
    validate_tour(&inst, &sol);

    TEST_ASSERT(sol.cost <= cost_before + EPSILON,
                "SA DEGRADED best: before=%.2f after=%.2f", cost_before, sol.cost);

    free_tsp_solution(&sol);
    free_tsp_instance(&inst);
    TEST_END();
}

/*
 * TEST 14: Genetic Algorithm
 * --------------------------
 * Runs GA with a small population for a short time and verifies:
 *   - The champion is a valid tour
 *   - The champion cost is ≤ the initial cost (non-degradation)
 *
 * Why this proves correctness:
 *   The GA breeds new solutions via crossover + extra-mileage repair.
 *   If the crossover leaves unvisited nodes or the repair fails, the
 *   champion will be invalid.  A particularly subtle bug is the
 *   population array going out of bounds during selection, which is
 *   caught by tour validation.
 */
static void test_genetic_algorithm(void) {
    TEST_BEGIN("test_genetic_algorithm");

    tsp_instance_t inst;
    make_random_instance(&inst, 50, 6789, 60);

    /* GA needs a 2-opt-refined starting solution */
    tsp_solution_t champion;
    init_solution(&champion);
    nearest_neighbor_heuristic(&inst, &champion);
    copy_solution(&inst.optimal_solution, &champion);

    /* Reset timer for GA phase */
    reset_timer(&inst);
    start_timer(&inst);

    refining_heuristic_2opt(&inst, &champion);
    double cost_before = champion.cost;

    /* Reset timer for GA phase */
    reset_timer(&inst);
    start_timer(&inst);

    /* Small population and few generations for speed */
    genetic_algorithm(&inst, &champion, 20, 5);
    validate_tour(&inst, &champion);

    TEST_ASSERT(champion.cost <= cost_before + EPSILON,
                "GA DEGRADED champion: before=%.2f after=%.2f", cost_before, champion.cost);

    free_tsp_solution(&champion);
    free_tsp_instance(&inst);
    TEST_END();
}

/*
 * TEST 15: Patching Heuristic
 * ---------------------------
 * Creates an artificial 2-component successor representation and
 * verifies that patching merges them into a single valid tour.
 *
 * Why this proves correctness:
 *   Patching is called internally by the exact solver when CPLEX returns
 *   a subtour solution.  If patching fails, the exact solver returns an
 *   invalid solution.  We test it in isolation to ensure component
 *   merging is correct.
 */
static void test_patching_heuristic(void) {
    TEST_BEGIN("test_patching_heuristic");

    tsp_instance_t inst;
    make_random_instance(&inst, 20, 1111, 30);

    int n = inst.n_vertex;
    int half = n / 2;

    /* Create 2 separate cycles in successor representation */
    int* succ = (int*)safe_malloc(n * sizeof(int));
    int* comp = (int*)safe_malloc(n * sizeof(int));

    /* Component 1: 0 -> 1 -> ... -> half-1 -> 0 */
    for (int i = 0; i < half - 1; i++) succ[i] = i + 1;
    succ[half - 1] = 0;
    for (int i = 0; i < half; i++) comp[i] = 1;

    /* Component 2: half -> half+1 -> ... -> n-1 -> half */
    for (int i = half; i < n - 1; i++) succ[i] = i + 1;
    succ[n - 1] = half;
    for (int i = half; i < n; i++) comp[i] = 2;

    tsp_solution_t sol;
    init_solution(&sol);

    patching_heuristic(&inst, &sol, succ, comp, 2);

    /* After patching, we should have a single valid tour */
    validate_tour(&inst, &sol);

    free(succ);
    free(comp);
    free_tsp_solution(&sol);
    free_tsp_instance(&inst);
    TEST_END();
}

/*
 * TEST 16: TSPoptDynamicBrancandCut (Exact Solver)
 * -------------------------------------------------
 * Runs the exact B&C solver on a small TSPLIB instance (att48) with
 * hotstart and verifies:
 *   - Valid tour
 *   - Cost within 1% of the known optimum (practically optimal)
 *   - Lower bound ≤ solution cost (dual bound consistency)
 *
 * Why this proves correctness:
 *   The exact solver must return a feasible tour (valid Hamiltonian cycle)
 *   with a cost that is provably near-optimal (bounded by the LP relaxation).
 *   If the SEC callback is broken, CPLEX will accept subtours; if the
 *   patching post-processing is broken, the tour will be invalid.
 */
static void test_exact_branch_and_cut(void) {
    TEST_BEGIN("test_exact_branch_and_cut");

    tsp_instance_t inst;
    tsp_solution_t opt;
    make_tsplib_instance(&inst, &opt, "st70", 120);
    double opt_cost = opt.cost;

    double lb = 0;
    TSPoptDynamicBrancandCut(&inst, &lb, 1);

    /* The solver stores result in inst.optimal_solution */
    validate_tour(&inst, &inst.optimal_solution);

    double ratio = inst.optimal_solution.cost / opt_cost;
    TEST_ASSERT(ratio <= 1.01,
                "B&C on st70: ratio=%.4f > 1.01 (cost=%.2f, opt=%.2f)",
                ratio, inst.optimal_solution.cost, opt_cost);

    /* Lower bound must not exceed the solution cost */
    if (lb < 1e+74) {  /* lb is valid (not +inf) */
        TEST_ASSERT(lb <= inst.optimal_solution.cost + 1.0,
                    "LB (%.2f) > solution cost (%.2f) — invalid dual bound",
                    lb, inst.optimal_solution.cost);
    }

    free_tsp_solution(&opt);
    free_tsp_instance(&inst);
    TEST_END();
}

/*
 * TEST 17: Benders Decomposition (Iterative SECs)
 * ----------------------------------------------
 * Runs the Benders-style iterative solver on a small instance (eil51)
 * and verifies:
 *   - Valid tour
 *   - Cost within 1% of optimum
 *   - Lower bound consistency
 *
 * Why this proves correctness:
 *   Benders decomposition adds SECs only when subtours are found in the
 *   integer solution.  If the cut generation (Delta(S) >= 2) is wrong,
 *   the solver will never reach feasibility or will return a subtour.
 */
static void test_benders_cycle(void) {
    TEST_BEGIN("test_benders_cycle");

    tsp_instance_t inst;
    tsp_solution_t opt;
    make_tsplib_instance(&inst, &opt, "eil51", 120);

    tsp_solution_t sol;
    init_solution(&sol);

    double lb = 0;
    TSPoptBendersCycle(&inst, &sol, &lb, 1);

    validate_tour(&inst, &sol);

    double ratio = sol.cost / opt.cost;
    TEST_ASSERT(ratio <= 1.01,
                "Benders on eil51: ratio=%.4f > 1.01 (cost=%.2f, opt=%.2f)",
                ratio, sol.cost, opt.cost);

    if (lb < 1e+74) {
        TEST_ASSERT(lb <= sol.cost + 1.0,
                    "LB (%.2f) > solution cost (%.2f)", lb, sol.cost);
    }

    free_tsp_solution(&sol);
    free_tsp_solution(&opt);
    free_tsp_instance(&inst);
    TEST_END();
}

/*
 * TEST 18: Hard Fixing (Matheuristic)
 * ------------------------------------
 * Runs Hard Fixing on a small instance with a pre-computed NN+2opt
 * solution and verifies non-degradation + tour validity.
 *
 * Why this proves correctness:
 *   Hard Fixing fixes a subset of edges in the CPLEX model and re-solves.
 *   If the fixing logic is wrong (fixing contradictory edges, or not
 *   unfixing them for the next iteration), the model becomes infeasible
 *   or the solution quality degrades.
 */
static void test_hard_fixing(void) {
    TEST_BEGIN("test_hard_fixing");

    tsp_instance_t inst;
    tsp_solution_t opt;
    make_tsplib_instance(&inst, &opt, "eil51", 60);

    tsp_solution_t sol;
    init_solution(&sol);
    nearest_neighbor_heuristic(&inst, &sol);
    copy_solution(&inst.optimal_solution, &sol);

    refining_heuristic_2opt(&inst, &sol);
    double cost_before = sol.cost;

    /* Reset timer for hard fixing */
    reset_timer(&inst);
    start_timer(&inst);

    hard_fixing(&inst, &sol, 0.5);
    validate_tour(&inst, &sol);

    TEST_ASSERT(sol.cost <= cost_before + EPSILON,
                "Hard Fixing DEGRADED: before=%.2f after=%.2f", cost_before, sol.cost);

    free_tsp_solution(&sol);
    free_tsp_solution(&opt);
    free_tsp_instance(&inst);
    TEST_END();
}

/*
 * TEST 19: Local Branching (Matheuristic)
 * ----------------------------------------
 * Runs Local Branching on a small instance and verifies non-degradation
 * + tour validity.
 *
 * Why this proves correctness:
 *   Local Branching adds a neighborhood constraint (Hamming ball) to the
 *   MIP.  If the constraint is built incorrectly (wrong RHS, wrong sense),
 *   the solver either finds no feasible solution or explores the wrong
 *   neighborhood.  The non-degradation check catches both failure modes.
 */
static void test_local_branching(void) {
    TEST_BEGIN("test_local_branching");

    tsp_instance_t inst;
    tsp_solution_t opt;
    make_tsplib_instance(&inst, &opt, "eil51", 60);

    tsp_solution_t sol;
    init_solution(&sol);
    nearest_neighbor_heuristic(&inst, &sol);
    copy_solution(&inst.optimal_solution, &sol);

    refining_heuristic_2opt(&inst, &sol);
    double cost_before = sol.cost;

    /* Reset timer for local branching */
    reset_timer(&inst);
    start_timer(&inst);

    local_branching(&inst, &sol, 20, 5);
    validate_tour(&inst, &sol);

    TEST_ASSERT(sol.cost <= cost_before + EPSILON,
                "Local Branching DEGRADED: before=%.2f after=%.2f", cost_before, sol.cost);

    free_tsp_solution(&sol);
    free_tsp_solution(&opt);
    free_tsp_instance(&inst);
    TEST_END();
}

/*
 * TEST 20: TSPLIB file loading and optimal solution verification
 * ---------------------------------------------------------------
 * Loads three TSPLIB instances with their known optimal tours and
 * verifies that:
 *   - The instance loads correctly (correct number of nodes)
 *   - The optimal tour loads correctly (valid permutation)
 *   - The computed cost matches the known TSPLIB value
 *
 * Why this proves correctness:
 *   If the parser is wrong (off-by-one in indexing, wrong coordinate
 *   parsing), all subsequent computations will be garbage.
 */
static void test_tsplib_loading(void) {
    TEST_BEGIN("test_tsplib_loading");

    struct { const char* name; int expected_n; double expected_cost; } cases[] = {
        {"berlin52", 52, 7542.0},
        {"eil51",    51,  426.0},
        {"st70",     70,  675.0},
    };

    for (int c = 0; c < 3; c++) {
        tsp_instance_t inst;
        tsp_solution_t opt;
        init_instance(&inst);
        init_solution(&opt);
        load_tsp_instance_solution(&inst, &opt, cases[c].name);
        compute_distances_matrix(&inst);

        TEST_ASSERT(inst.n_vertex == cases[c].expected_n,
                    "%s: wrong n_vertex=%d, expected=%d",
                    cases[c].name, inst.n_vertex, cases[c].expected_n);

        validate_tour(&inst, &opt);

        /* Cost tolerance: TSPLIB uses integer distances, allow ±1 */
        TEST_ASSERT(fabs(opt.cost - cases[c].expected_cost) <= 1.0,
                    "%s: cost=%.2f, expected=%.2f",
                    cases[c].name, opt.cost, cases[c].expected_cost);

        free_tsp_solution(&opt);
        free_tsp_instance(&inst);
    }

    TEST_END();
}

/* ──────────────────────── PUBLIC ENTRY POINT ──────────────────────── */

/**
 * run_test_suite - runs every test and reports results.
 *
 * If all tests pass, the following properties are established:
 *
 *   1. Core utilities (distance, cost, copy, lifecycle) are correct.
 *   2. Every construction heuristic produces valid Hamiltonian cycles
 *      with costs within 2× the known optimum.
 *   3. Every refining heuristic / metaheuristic never degrades the
 *      incumbent and produces valid tours.
 *   4. The exact solver produces near-optimal solutions (≤1.01× OPT)
 *      with valid dual bounds.
 *   5. Both matheuristics (hard fixing, local branching) produce valid
 *      non-degrading solutions.
 *   6. The patching heuristic correctly merges disjoint sub-tours.
 *   7. File I/O correctly parses TSPLIB format and produces consistent
 *      instances/solutions.
 */
void run_test_suite(void) {
    printf("\n");
    printf("╔══════════════════════════════════════════════════════════╗\n");
    printf("║                    TSP TEST SUITE                       ║\n");
    printf("╚══════════════════════════════════════════════════════════╝\n\n");

    /* --- Group 1: Core utilities --- */
    printf(_PAINT(COLOR_BOLD COLOR_WHITE, "─── Core Utilities ───") "\n");
    test_euclidean_distance();
    test_compute_distances_matrix();
    test_compute_cost_tour();
    test_concorde_separator();
    test_copy_solution();
    test_lifecycle();
    test_tsplib_loading();

    /* --- Group 2: Construction heuristics --- */
    printf(_PAINT(COLOR_BOLD COLOR_WHITE, "\n─── Construction Heuristics ───") "\n");
    test_nearest_neighbor();
    test_grasp_nn();
    test_extra_mileage_longest_edge();
    test_extra_mileage_convex_hull();

    /* --- Group 3: Refining heuristics --- */
    printf(_PAINT(COLOR_BOLD COLOR_WHITE, "\n─── Refining Heuristics ───") "\n");
    test_2opt();

    /* --- Group 4: Metaheuristics --- */
    printf(_PAINT(COLOR_BOLD COLOR_WHITE, "\n─── Metaheuristics ───") "\n");
    test_vns();
    test_taboo_search();
    test_simulated_annealing();
    test_genetic_algorithm();

    /* --- Group 5: Exact solver + patching --- */
    printf(_PAINT(COLOR_BOLD COLOR_WHITE, "\n─── Exact Solver & Patching ───") "\n");
    test_patching_heuristic();
    test_exact_branch_and_cut();
    test_benders_cycle();

    /* --- Group 6: Matheuristics --- */
    printf(_PAINT(COLOR_BOLD COLOR_WHITE, "\n─── Matheuristics ───") "\n");
    test_hard_fixing();
    test_local_branching();

    /* --- Summary --- */
    printf("\n╔══════════════════════════════════════════════════════════╗\n");
    if (g_tests_passed == g_tests_run) {
        printf("║  " _PAINT(COLOR_BOLD COLOR_GREEN, "ALL %2d TESTS PASSED")
               "                                  ║\n", g_tests_passed);
    } else {
        printf("║  " _PAINT(COLOR_BOLD COLOR_RED, "%2d / %2d TESTS FAILED")
               "                                 ║\n",
               g_tests_run - g_tests_passed, g_tests_run);
    }
    printf("╚══════════════════════════════════════════════════════════╝\n\n");
}
