set -eu
export ASAN_OPTIONS=detect_leaks=1
g++ -std=c++17 -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -Ishared tests/tests.cpp shared/{office,scenes,mascots,clock,ui,protocol}.cpp -o build/sanity
build/sanity
