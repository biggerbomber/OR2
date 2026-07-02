# Branch-and-Cut Performance Problems

## Resolution status

The issues below have been addressed in the current implementation:

- Callback workspaces now follow the actual CPLEX thread count instead of a fixed count of 128.
- Fractional solutions use a capacitated global min-cut separator adapted from Concorde rather than the near-integrality scan.
- Patching, callback logging, and dense heuristic-solution submission were removed from the relaxation callback.
- Model columns are submitted to CPLEX in one batch.
- Generic callbacks now use CPLEX's default search and reduced-LP settings.
- Unexpected callback thread IDs return an error instead of sharing workspace zero.

Fractional min-cut separation intentionally runs at every relaxation and emits at most 16 unique cuts per invocation. This is an aggressive setting: it strengthens the relaxation but can spend more time in separation on large instances. Candidate SEC rejection remains enabled independently to preserve exactness.

The separator in `src/concorde.c` retains Concorde's academic-use notice. This project must therefore remain within academic research or coursework unless separate permission is obtained from the Concorde authors.

The current branch-and-cut implementation contains several performance bottlenecks. The most important problems are in `src/exact.c` and `src/heuristic.c`.

## 1. Excessive per-thread memory allocation

In `src/exact.c:406-432`, the solver always allocates 128 callback workspaces, regardless of how many threads CPLEX actually uses.

Each workspace contains several arrays proportional to the number of edges, which is `n(n-1)/2`. The approximate total memory consumption is:

| Cities | Approximate workspace memory |
|---:|---:|
| 500 | 320 MB |
| 1,000 | 1.28 GB |
| 3,000 | 11.5 GB |

This can cause poor cache behavior, swapping, or allocation failure. The existing `_setup_callback_data()` function already allocates workspaces using the actual CPLEX thread count and should be reused.

## 2. Expensive relaxation callback that usually does nothing

In `src/exact.c:266-275`, every relaxation callback:

1. Retrieves all `O(n^2)` edge-variable values from CPLEX.
2. Scans every value and calls `round()`.
3. Usually exits because the solution is too fractional.

Relaxation callbacks may be invoked at thousands of branch-and-bound nodes, so this creates substantial overhead without generating useful cuts in most calls.

## 3. Weak fractional SEC separation

The relaxation callback only searches for subtours when all variables are within `0.1` of an integer. The `build_sol()` function also considers only edges whose value is greater than `0.5`.

This is not a general separation algorithm for fractional subtour elimination constraints. Proper fractional separation normally requires a connected-component or minimum-cut algorithm on the fractional support graph.

As a result, the implementation:

- Misses many useful fractional SECs.
- Pays the relaxation-callback cost anyway.
- Mostly duplicates work that the candidate callback already performs on integer solutions.

Until proper minimum-cut separation is implemented, using only the candidate callback for lazy SECs will likely be faster.

## 4. Expensive patching heuristic inside the callback

In `src/exact.c:281-301`, the relaxation callback executes `patching_heuristic()` whenever it finds multiple components.

The heuristic in `src/heuristic.c:1312-1365` repeatedly scans pairs of vertices for every component merge. Its worst-case cost is approximately `O(n^2 * number_of_components)`. It also allocates memory and writes log messages.

Running this work inside a callback pauses the corresponding CPLEX worker and can significantly slow the search.

## 5. Dense heuristic-solution submission

In `src/exact.c:290-299`, the callback:

- Clears the complete `O(n^2)` solution vector.
- Fills the `n` selected tour edges.
- Submits all `O(n^2)` indices and values to CPLEX.

A tour contains only `n` selected edges, so submitting the complete dense vector causes unnecessary memory traffic and API overhead.

## 6. One CPLEX call for every model column

In `src/exact.c:24-34`, `CPXnewcols()` is called separately for every edge.

For 1,000 cities this produces 499,500 individual API calls. The columns should instead be created in one batch, or in reasonably sized batches.

## 7. Potentially restrictive CPLEX configuration

In `src/exact.c:385-387`, the implementation forces traditional MIP search and disables reduced callback LPs.

These settings may be needed by assumptions in the current callback, but they also prevent CPLEX from using some of its normal optimizations. They should be benchmarked again after simplifying the callback.

## 8. Unsafe fallback to workspace zero

In `src/exact.c:245-251`, an invalid or unavailable callback thread ID is mapped to workspace zero.

If this happens concurrently, multiple threads can modify the same arrays. This may cause cache contention, data races, and potentially corrupted cuts.

## Recommended fix order

1. Allocate workspaces using the actual CPLEX thread count.
2. Temporarily remove the relaxation context and retain candidate lazy SECs.
3. Remove patching and dense heuristic-solution submission from the callback.
4. Batch model-column creation.
5. Implement proper fractional minimum-cut separation.
6. Benchmark CPLEX search and reduced-LP settings after simplifying the callback.

The project is currently configured as a Release build, so missing compiler optimization is not the source of the observed slowdown.
