# --------------------------------------------------
# Makefile — coverage target for syringe pump tests
#
# COMMANDS:
#   make build    → compile host tests
#   make test     → run all tests
#   make coverage → run tests + generate HTML report
#   make clean    → delete build folder
#
# REQUIREMENTS (install these first):
#   sudo apt install lcov
#   sudo apt install libgtest-dev
# --------------------------------------------------

BUILD_DIR = build_test

# --------------------------------------------------
# build — configure and compile
# --------------------------------------------------
build:
	mkdir -p $(BUILD_DIR)
	cd $(BUILD_DIR) && cmake -DUNIT_TEST=ON ..
	cd $(BUILD_DIR) && make

# --------------------------------------------------
# test — run the test binary
# --------------------------------------------------
test: build
	cd $(BUILD_DIR) && ./syringe_pump_tests

# --------------------------------------------------
# coverage — full pipeline:
#   1. compile
#   2. run tests        → generates .gcda files
#   3. collect data     → lcov reads .gcda files
#   4. filter           → remove system headers
#   5. generate HTML    → open in browser
#   6. print summary    → shows % in terminal
# --------------------------------------------------
coverage: build
	@echo ""
	@echo "========================================="
	@echo " Step 1: Running tests..."
	@echo "========================================="
	cd $(BUILD_DIR) && ./syringe_pump_tests

	@echo ""
	@echo "========================================="
	@echo " Step 2: Collecting coverage data..."
	@echo "========================================="
	lcov \
	    --capture \
	    --directory $(BUILD_DIR) \
	    --output-file $(BUILD_DIR)/coverage_raw.info \
	    --ignore-errors mismatch \
	    --rc lcov_branch_coverage=1

	@echo ""
	@echo "========================================="
	@echo " Step 3: Removing system headers..."
	@echo "========================================="
	lcov \
	    --remove $(BUILD_DIR)/coverage_raw.info \
	    '/usr/*' \
	    '*/tests/*' \
	    '*/stubs/*' \
	    '*/gtest/*' \
	    --output-file $(BUILD_DIR)/coverage.info \
	    --ignore-errors unused
	    --rc lcov_branch_coverage=1

	@echo ""
	@echo "========================================="
	@echo " Step 4: Generating HTML report..."
	@echo "========================================="
	genhtml \
	    $(BUILD_DIR)/coverage.info \
	    --output-directory $(BUILD_DIR)/coverage_html \
	    --branch-coverage \
	    --title "Syringe Pump Coverage"

	@echo ""
	@echo "========================================="
	@echo " Step 5: Coverage Summary"
	@echo "========================================="
	lcov \
	    --summary $(BUILD_DIR)/coverage.info \
	    --rc lcov_branch_coverage=1

	@echo ""
	@echo "HTML report → $(BUILD_DIR)/coverage_html/index.html"
	@echo "Open with:    xdg-open $(BUILD_DIR)/coverage_html/index.html"
	@echo ""

# --------------------------------------------------
# clean — wipe build folder
# --------------------------------------------------
clean:
	rm -rf $(BUILD_DIR)
	@echo "Cleaned."

.PHONY: build test coverage clean
