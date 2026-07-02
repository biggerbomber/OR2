#include "tsp.h"

#define PERFPROF_INSTANCES 15
#define PERFPROF_TIMELIMIT 60.0
#define PERFPROF_CONSTRUCTION_FRACTION 0.10

static double wall_time(void) {
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static int instance_size(int index, int exact) {
    int lower[3] = {20, exact ? 50 : 200, exact ? 150 : 501};
    int upper[3] = {50, exact ? 150 : 500, exact ? 300 : 1000};
    int tier = index / 5;

    srand(12345 + index);
    return lower[tier] + rand() % (upper[tier] - lower[tier] + 1);
}

static void initialize_instance(tsp_instance_t* instance, int n_vertex, int seed) {
    init_instance(instance);
    instance->n_vertex = n_vertex;
    instance->seed = seed;
    instance->timelimit_sec = PERFPROF_TIMELIMIT;
    generate_random_instance(instance);
    if (IS_DISTANCES_ENABLED) compute_distances_matrix(instance);
}

static void construct_starting_solution(tsp_instance_t* instance, tsp_solution_t* solution) {
    instance->timelimit_sec = PERFPROF_TIMELIMIT * PERFPROF_CONSTRUCTION_FRACTION;
    grasp_nearest_neighbor_heuristic(instance, solution, 1);
    instance->timelimit_sec = PERFPROF_TIMELIMIT;
}

static void run_heuristic(int method, int n_vertex, int seed, double* cost, double* elapsed) {
    tsp_instance_t instance;
    tsp_solution_t solution;
    initialize_instance(&instance, n_vertex, seed);
    init_solution(&solution);

    double start = wall_time();
    start_timer(&instance);
    if (method == 0) {
        grasp_nearest_neighbor_heuristic(&instance, &solution, 1);
    } else {
        construct_starting_solution(&instance, &solution);
        srand(seed);
        if (method == 1) refining_heuristic_2opt(&instance, &solution);
        else if (method == 2) vns(&instance, &solution, 4000, 30, 100);
        else if (method == 3) taboo_search(&instance, &solution, 0, 50, 0.25);
        else genetic_algorithm(&instance, &solution, 10, 10000);
    }

    *elapsed = wall_time() - start;
    *cost = solution.cost;
    if (instance.optimal_solution.tour && instance.optimal_solution.cost < *cost) {
        *cost = instance.optimal_solution.cost;
    }

    free_tsp_solution(&solution);
    free_tsp_instance(&instance);
}

static void run_matheuristic(int method, int n_vertex, int seed, double* cost, double* elapsed) {
    tsp_instance_t instance;
    tsp_solution_t solution;
    initialize_instance(&instance, n_vertex, seed);
    init_solution(&solution);

    double start = wall_time();
    start_timer(&instance);
    construct_starting_solution(&instance, &solution);
    srand(seed);
    if (method == 0) hard_fixing(&instance, &solution, 0.7);
    else local_branching(&instance, &solution, 5, 5);

    *elapsed = wall_time() - start;
    *cost = solution.cost;
    free_tsp_solution(&solution);
    free_tsp_instance(&instance);
}

static double run_exact(int method, int n_vertex, int seed) {
    tsp_instance_t instance;
    tsp_solution_t solution;
    double lower_bound = 0.0;
    initialize_instance(&instance, n_vertex, seed);
    instance.timelimit_sec = 600;
    init_solution(&solution);

    double start = wall_time();
    start_timer(&instance);
    if (method == 0) {  
        TSPoptBendersCycle(&instance, &solution, &lower_bound, 1);
        printf("[benders cost] : %f, ", solution.cost);
    }
    else {
        TSPoptDynamicBrancandCut(&instance, &lower_bound, 1);
        printf(" [b&c cost] : %f \n", instance.optimal_solution.cost);
    }
    double elapsed = wall_time() - start;

    free_tsp_solution(&solution);
    free_tsp_instance(&instance);
    return elapsed;
}

static int generate_heuristic_profile(void) {
    FILE* cost_file = fopen("heuristic_cost.csv", "w");
    FILE* time_file = fopen("heuristic_time.csv", "w");
    if (!cost_file || !time_file) {
        if (cost_file) fclose(cost_file);
        if (time_file) fclose(time_file);
        fprintf(stderr, "Failed to open heuristic performance profile CSV files.\n");
        return 1;
    }

    fprintf(cost_file, "5,GRASP,GRASP + 2-opt,VNS,TABOO search,Genetic algorithm\n");
    fprintf(time_file, "5,GRASP,GRASP + 2-opt,VNS,TABOO search,Genetic algorithm\n");
    for (int i = 0; i < PERFPROF_INSTANCES; i++) {
        int n_vertex = instance_size(i, 0);
        fprintf(cost_file, "inst_%d_%d", i, n_vertex);
        fprintf(time_file, "inst_%d_%d", i, n_vertex);
        for (int method = 0; method < 5; method++) {
            double cost, elapsed;
            run_heuristic(method, n_vertex, i + 1, &cost, &elapsed);
            fprintf(cost_file, ",%lf", cost);
            fprintf(time_file, ",%lf", elapsed);
        }
        fprintf(cost_file, "\n");
        fprintf(time_file, "\n");
        fflush(cost_file);
        fflush(time_file);
        printf("Heuristic instance %d/%d completed (n=%d)\n", i + 1, PERFPROF_INSTANCES, n_vertex);
    }

    fclose(cost_file);
    fclose(time_file);
    return 0;
}

static int generate_matheuristic_profile(void) {
    FILE* cost_file = fopen("matheuristic_cost.csv", "w");
    FILE* time_file = fopen("matheuristic_time.csv", "w");
    if (!cost_file || !time_file) {
        if (cost_file) fclose(cost_file);
        if (time_file) fclose(time_file);
        fprintf(stderr, "Failed to open matheuristic performance profile CSV files.\n");
        return 1;
    }

    fprintf(cost_file, "2,Hard fixing,Local branching\n");
    fprintf(time_file, "2,Hard fixing,Local branching\n");
    for (int i = 0; i < PERFPROF_INSTANCES; i++) {
        int n_vertex = instance_size(i, 0);
        fprintf(cost_file, "inst_%d_%d", i, n_vertex);
        fprintf(time_file, "inst_%d_%d", i, n_vertex);
        for (int method = 0; method < 2; method++) {
            double cost, elapsed;
            run_matheuristic(method, n_vertex, i + 1, &cost, &elapsed);
            fprintf(cost_file, ",%lf", cost);
            fprintf(time_file, ",%lf", elapsed);
        }
        fprintf(cost_file, "\n");
        fprintf(time_file, "\n");
        fflush(cost_file);
        fflush(time_file);
        printf("Matheuristic instance %d/%d completed (n=%d)\n", i + 1, PERFPROF_INSTANCES, n_vertex);
    }

    fclose(cost_file);
    fclose(time_file);
    return 0;
}

static int generate_exact_profile(void) {
    FILE* time_file = fopen("exact_time.csv", "w");
    if (!time_file) {
        fprintf(stderr, "Failed to open exact performance profile CSV file.\n");
        return 1;
    }

    fprintf(time_file, "2,Benders,Branch and cut\n");
    for (int i = 0; i < PERFPROF_INSTANCES; i++) {
        int n_vertex = instance_size(i, 1);
        fprintf(time_file, "inst_%d_%d", i, n_vertex);
        for (int method = 0; method < 2; method++) {
            fprintf(time_file, ",%lf", run_exact(method, n_vertex, i + 1));
        }
        fprintf(time_file, "\n");
        fflush(time_file);
        printf("Exact instance %d/%d completed (n=%d)\n", i + 1, PERFPROF_INSTANCES, n_vertex);
    }

    fclose(time_file);
    return 0;
}

static int generate_hexaly_profile(void) {
    FILE* cost_file = fopen("hexaly_cost.csv", "w");
    if (!cost_file) {
        fprintf(stderr, "Failed to open Hexaly performance profile CSV file.\n");
        return 1;
    }

    fprintf(cost_file, "1,Hexaly\n");
    for (int i = 0; i < PERFPROF_INSTANCES; i++) {
        int n_vertex = instance_size(i, 0);
        tsp_instance_t instance;
        tsp_solution_t solution;
        initialize_instance(&instance, n_vertex, i + 1);
        init_solution(&solution);
        solution.n_vertex = n_vertex;
        solution.tour = (int*)safe_malloc(n_vertex * sizeof(int));

        start_timer(&instance);
        solve_hexaly(&instance, &solution);

        fprintf(cost_file, "inst_%d_%d,%lf\n", i, n_vertex, solution.cost);
        fflush(cost_file);
        printf("Hexaly instance %d/%d completed (n=%d)\n", i + 1, PERFPROF_INSTANCES, n_vertex);

        free_tsp_solution(&solution);
        free_tsp_instance(&instance);
    }

    fclose(cost_file);
    return 0;
}

int generate_performance_profile(const char* group) {
    if (strcmp(group, "HEURISTIC") == 0) return generate_heuristic_profile();
    if (strcmp(group, "EXACT") == 0) return generate_exact_profile();
    if (strcmp(group, "MATHEURISTIC") == 0) return generate_matheuristic_profile();
    if (strcmp(group, "HEXALY") == 0) return generate_hexaly_profile();

    fprintf(stderr, "Unknown performance profile group '%s'. Use HEURISTIC, EXACT, MATHEURISTIC, or HEXALY.\n", group);
    return 1;
}
