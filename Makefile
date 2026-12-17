.PHONY: sim test windows firmware release run
sim:
	tools/deps
	cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
	cmake --build build -j6
run: sim
	./build/pid-sim --demo six
test: sim
	cargo build --release --locked --manifest-path companion/Cargo.toml
	ctest --test-dir build --output-on-failure
	cargo test --locked --manifest-path companion/Cargo.toml
	python3 tests/review.py
	python3 tests/edge_cases.py
	python3 tests/bridge.py
	python3 tests/serial.py
	bash tests/sdl.sh
	bash tests/sanitize.sh
windows:
	tools/windows
firmware:
	tools/firmware
release: test
	tools/release
