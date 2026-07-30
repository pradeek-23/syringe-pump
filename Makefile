
# --------------------------------------------------
# Makefile — coverage target for syringe pump tests
#
# COMMANDS:
#   make build    → compile host tests
#   make test     → run all tests
#   make coverage → run tests + generate HTML report + ENFORCE 100% coverage
#   make clean    → delete build folder
#
# REQUIREMENTS (install these first):
#   sudo apt install lcov
#   sudo apt install libgtest-dev
#
# CI NOTE:
#   `make coverage` now exits non-zero if line or branch
#   coverage is below 100% — this is what makes it usable
#   as a real CI gate, per the spec requirement:
#   "CI target: 'make coverage' must pass with zero
#    uncovered lines"
#
#   NOTE: --fail-under-lines is a valid `lcov` option, but
#   --fail-under-branches is NOT supported by lcov 2.0-1
#   (the version on this machine and on GitHub CI runners).
#   Line coverage is gated natively; branch coverage is
#   gated manually below via a parsed percentage check.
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
#   5. generate HTML    → report only, no gating here
#   6. enforce gate      → lcov --fail-under-lines + manual branch check
#   7. print summary    → shows % in terminal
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
	    --ignore-errors unused \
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
	@echo " Step 5: Enforcing 100% coverage gate..."
	@echo "========================================="
	lcov \
	    --summary $(BUILD_DIR)/coverage.info \
	    --rc lcov_branch_coverage=1 \
	    --fail-under-lines 100
	@BRANCH_PCT=$$(lcov --summary $(BUILD_DIR)/coverage.info --rc lcov_branch_coverage=1 2>/dev/null | grep 'branches' | grep -oE '[0-9]+\.[0-9]+' | head -1); \
	echo "Branch coverage: $$BRANCH_PCT%"; \
	if [ "$$(echo "$$BRANCH_PCT < 100" | bc -l)" = "1" ]; then \
	  echo "FAIL: branch coverage $$BRANCH_PCT% is below 100%"; \
	  exit 1; \
	fi

	@echo ""
	@echo "========================================="
	@echo " Step 6: Coverage Summary"
	@echo "========================================="
	lcov \
	    --summary $(BUILD_DIR)/coverage.info \
	    --rc lcov_branch_coverage=1

	@echo ""
	@echo "HTML report → $(BUILD_DIR)/coverage_html/index.html"
	@echo "Open with:    xdg-open $(BUILD_DIR)/coverage_html/index.html"
	@echo ""
	@echo "COVERAGE GATE PASSED — 100% lines and branches covered."
	@echo ""

# --------------------------------------------------
# clean — wipe build folder
# --------------------------------------------------
clean:
	rm -rf $(BUILD_DIR)
	@echo "Cleaned."


.PHONY: build test coverage clean
