# Traveling Salesman Problem (TSP) Solver Framework

This project is a modular, C-based framework for solving the symmetric Traveling Salesman Problem (TSP). It was developed as part of a Master's Thesis in Computer Engineering at the University of Padova.

## Project Overview

The framework provides a common interface to parse TSPLIB instances, generate reproducible synthetic Euclidean instances, and solve them using a wide variety of algorithms:

- **Constructive Heuristics**: Nearest Neighbor (with "All Starts" variant), Extra Mileage.
- **Refining Heuristics**: 2-Opt Local Search (Best Improvement).
- **Metaheuristics**: GRASP, Variable Neighborhood Search (VNS), Tabu Search (with dynamic triangular tenure), Simulated Annealing, and a Genetic Algorithm (with mass extinction).
- **Exact Methods**: Benders Decomposition (Iterative Subtour Elimination Constraint addition) and Branch-and-Cut (using CPLEX generic callbacks). The exact methods also leverage a self-contained adaptation of Concorde's minimum-cut routine for fractional subtour separation.
- **Matheuristics**: Cost-biased Hard Fixing and Local Branching (Soft Fixing).
- **Hexaly Integration**: The framework also integrates the Hexaly Local Solver via its C++ bindings as a powerful commercial benchmark.

## Thesis Discussion & Results

As discussed in the accompanying thesis (`BarbatoCasucciOR2Thesis.pdf`), the implemented methods were evaluated on controlled synthetic instances using performance profiles:
- **Heuristics**: Simple greedy constructions provide a fast starting point but require local refinement. Among the custom heuristics, the Genetic Algorithm achieved the best aggregate results under a fixed time budget, remaining within 0.5% of the best cost.
- **Exact Methods**: Branch-and-Cut outperformed Benders Decomposition by retaining the search tree while separating SECs via callbacks.
- **Matheuristics**: Local Branching slightly outperformed Hard Fixing, but both underperformed compared to the Genetic Algorithm on these instances.
- **Conclusion**: Hexaly outperformed all custom methods, confirming the hypothesis that no single algorithm is universally superior and the most effective solvers rely on integrating multiple complementary heuristic strategies.