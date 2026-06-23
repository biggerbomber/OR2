
/*
Hexaly is a powerful metaheuristic that works as a black box, when we implemented taboo search or simulated
anneling we had to write the logic for neighborhood structures (2opt-swaps) and manually had to tune the parameters
like taboo tenure and cooling schedule. Hexaly's engine analizes the structure of the matematical model to
generate optimal neighborhood moves and tune parameters.

Instead of traditional solvers that rely heavily on linear algebra and relaxations, Hexaly natively supports CP
constructs. Using logic operators, non linear functions and highly structured variables like: list which 
inherently imposes a alldifferent constraint that prevents subtours) these constraints are exploited aggressively
to prune the search space.

while cplex relies on branch and bound + cutting planes on relaxations
hexaly is a "model and run heuristic solver"
relies on autonomous local search + constraint programming

CPLEX SOLVES:
min cTx
    Ax>=b
    x>=0

finding the variables x that minimize the cost function and that satisfy the constraints matrix A

instead of writing a matrix of constraints in hexaly we build the CDAG

-leaf nodes are your decision variables (a boolean x or a permutation of the nodes)
-intermediate nodes are matematical operators (sum, at, count , and/or)
-root nodes are your constraints and objective functions  

Since the model is a CDAG when the engine attempts a neighbourhood move (like swapping 2 node) it doesn't recalculate the
whole cost function it only updates specific node in the graph affected by the move

*/

#include "optimizer/hexalyoptimizer.h"
#include <iostream>
#include <vector>

using namespace hexaly;

extern "C" {
    #include "tsp.h"

    void solve_hexaly(tsp_instance_t* instance, tsp_solution_t* solution) {
        try {
            int n = instance->n_vertex;
            
            // 1. Initialize the Hexaly Optimizer environment
            HexalyOptimizer optimizer;
            HxModel model = optimizer.getModel();

            // 2. Define the main decision variable: a sequence/permutation of nodes
            HxExpression tour = model.listVar(n);

            // Constraint: The tour must contain all vertices exactly once
            model.addConstraint(model.eq(model.count(tour), n));

            // 3. Prepare the distance matrix as a flat vector for Hexaly
            // Assuming your instance uses a flat array or a 2D matrix structure.
            // Adjust the indexing logic 'instance->distance_matrix[i * n + j]' if yours is different (e.g., double**)
            std::vector<hxint> flat_distances(n * n);
            for (int i = 0; i < n; ++i) {
                for (int j = 0; j < n; ++j) {
                    // Hexaly integers expect 'hxint' (long long) types. 
                    // Note: If distances are floating point, consider scaling them.
                    flat_distances[i * n + j] = static_cast<hxint>(instance->_distances[i * n + j]);
                }
            }
            HxExpression distance_array = model.array(flat_distances.begin(), flat_distances.end());

            // 4. Build the objective function using a lambda expression over the CDAG
            // This function maps the index 'i' in the list to the edge weight from tour[i] to tour[i+1]
            HxExpression dist_selector = model.createLambdaFunction([&](HxExpression i) {
                HxExpression current_node = model.at(tour, i);
                HxExpression next_node = model.at(tour, i + 1);
                // Flattened matrix index lookup: current_node * n + next_node
                HxExpression flat_index = current_node * n + next_node;
                return model.at(distance_array, flat_index);
            });

            // Sum up the transitions from index 0 up to n-2
            // The lambda is applied to the whole index range [0,n-1] summing the distances of adjancent nodes in the index range
            HxExpression total_distance = model.sum(model.range(0, n - 1), dist_selector);
            
            // Add the closing edge of the loop: from tour[n-1] back to tour[0]
            HxExpression last_node = model.at(tour, n - 1);
            HxExpression first_node = model.at(tour, 0);
            HxExpression return_index = last_node * n + first_node;
            
            total_distance = total_distance + model.at(distance_array, return_index);

            // 5. Minimize the total distance path
            model.minimize(total_distance);
            model.close();

            // 6. Set execution parameters (e.g., stop after 10 seconds for the live demo)
            optimizer.getParam().setTimeLimit(instance->timelimit_sec > 0 ? instance->timelimit_sec : 10.0); 
            
            // Execute local search engine
            optimizer.solve();

            // 7. Extract the solution sequence back into your C solution structure
            HxCollection tour_collection = tour.getCollectionValue();
            
            solution->cost = (double)total_distance.getValue(); // update objective value
            for (int i = 0; i < n; ++i) {
                solution->tour[i] = (int)tour_collection.get(i);
            }
            // Ensure you close the loop array marker if your C code expects it at index [n]
            // Note: tour array is sized n_vertex; closing the loop is implicit in the permutation representation.

            std::cout << "\n[Hexaly Solved] Vertices: " << n 
                      << " | Found Objective: " << solution->cost << std::endl;

        } catch (const std::exception& e) {
            std::cerr << "Hexaly runtime error: " << e.what() << std::endl;
        }
    }
}