VALGRINDING

valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes --verbose ./build/TSP -n 100 -seed 100 -tl 15 -cnstr em -2opt -gen_time 0.2